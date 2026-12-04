// HouseDoor.cpp

#include "HouseDoor.h"
#include "CombatPlayerController.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "FlyGameHUDStyle.h"
#include "FlyHouseSubsystem.h"
#include "FlySpawner.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** the locked door jiggles this long when grappled */
    constexpr float DoorRattleSeconds = 0.5f;

    /** "the door is locked" comes at most this often */
    constexpr double DoorLockedMessageEvery = 3.0;

    /** a point this far past the wall's face counts as in that room (the doorway itself is in between) */
    constexpr float DoorSideMargin = 20.f;

    // the handle: 30 x 150 x 30 cm (the old kitchen door's), 70 cm in from the free edge, 900 cm up
    const FVector DoorHandleSize(30.0, 150.0, 30.0);
    constexpr float DoorHandleFromEdge = 70.f;
    constexpr float DoorHandleHeight = 900.f;

    /** Fly.OpenDoor: opens the living room door right now, locked or not (for testing) */
    void DoorOpenNow(UWorld* World)
    {
        int32 Opened = 0;
        for (TActorIterator<AHouseDoor> It(World); It; ++It)
        {
            It->ForceOpen();
            ++Opened;
        }
        UE_LOG(LogTemp, Display, TEXT("Fly.OpenDoor: opened %d door(s)"), Opened);
    }

    FAutoConsoleCommandWithWorld DoorOpenNowCommand(
        TEXT("Fly.OpenDoor"),
        TEXT("Opens the living room door right now, even before generation 1 is dead."),
        FConsoleCommandWithWorldDelegate::CreateStatic(&DoorOpenNow));
}

AHouseDoor::AHouseDoor()
{
    PrimaryActorTick.bCanEverTick = true;   // swings in Tick

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Root->SetMobility(EComponentMobility::Movable);
    RootComponent = Root;

    Swing = CreateDefaultSubobject<USceneComponent>(TEXT("Swing"));
    Swing->SetupAttachment(Root);
    Swing->SetMobility(EComponentMobility::Movable);

    Slab = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Slab"));
    HandleKitchen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandleKitchen"));
    HandleLiving = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandleLiving"));
    for (UStaticMeshComponent* Part : { Slab.Get(), HandleKitchen.Get(), HandleLiving.Get() })
    {
        Part->SetupAttachment(Swing);
        Part->SetMobility(EComponentMobility::Movable);
        if (CubeMesh.Succeeded())
        {
            Part->SetStaticMesh(CubeMesh.Object);
        }
    }
    HandleKitchen->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // the slab is enough to bump into
    HandleLiving->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AHouseDoor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    // the basic cube is 100 cm and centered: scale and move it to the door's size, the hinge at the origin
    Slab->SetRelativeScale3D(FVector(DoorThickness, DoorWidth, DoorHeight) / 100.0);
    Slab->SetRelativeLocation(FVector(-DoorThickness * 0.5f, DoorWidth * 0.5f, DoorHeight * 0.5f));
    const float HandleY = DoorWidth - DoorHandleFromEdge;
    HandleKitchen->SetRelativeScale3D(DoorHandleSize / 100.0);
    HandleKitchen->SetRelativeLocation(FVector(-DoorThickness - DoorHandleSize.X * 0.5, HandleY, DoorHandleHeight));
    HandleLiving->SetRelativeScale3D(DoorHandleSize / 100.0);
    HandleLiving->SetRelativeLocation(FVector(DoorHandleSize.X * 0.5, HandleY, DoorHandleHeight));
}

void AHouseDoor::BeginPlay()
{
    Super::BeginPlay();

    bWasUnlocked = IsUnlocked();   // no "unlocked" message if it already was at the start
    if (UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this))
    {
        House->AddDoor(this);   // so flies can find their way through
    }
}

void AHouseDoor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // tell the player the moment generation 1 dies
    UnlockCheckTimer -= DeltaTime;
    if (UnlockCheckTimer <= 0.f)
    {
        UnlockCheckTimer = 0.5f;
        const bool bUnlocked = IsUnlocked();
        if (bUnlocked && !bWasUnlocked && !bOpen)
        {
            ShowMessage(true, TEXT("THE DOOR UNLOCKED"), FString::Printf(TEXT("GRAPPLE IT TO OPEN %s"), *RoomLabel), 3.5f);
        }
        bWasUnlocked = bUnlocked;
    }

    // swing toward open, plus a jiggle when it's grappled while locked
    Angle = FMath::FInterpTo(Angle, bOpen ? OpenAngle : 0.f, DeltaTime, SwingSpeed);
    float Jiggle = 0.f;
    if (RattleLeft > 0.f)
    {
        RattleLeft = FMath::Max(RattleLeft - DeltaTime, 0.f);
        Jiggle = FMath::Sin(RattleLeft * 60.f) * 1.5f * (RattleLeft / DoorRattleSeconds);
    }
    Swing->SetRelativeRotation(FRotator(0.f, Angle + Jiggle, 0.f));
}

void AHouseDoor::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
    bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
    Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

    if (Other && Other->GetClass()->GetName().Contains(OpenerKeyword))
    {
        TryOpen();
    }
}

bool AHouseDoor::TryOpen()
{
    if (bOpen)
    {
        return true;
    }
    if (IsUnlocked())
    {
        bOpen = true;   // stays open for good, so the banana can never get shut out of a room
        BP_OnOpened();
        return true;
    }

    // still locked: jiggle, and say why
    RattleLeft = DoorRattleSeconds;
    BP_OnLockedRattle();
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastLockedMessageTime > DoorLockedMessageEvery)
    {
        LastLockedMessageTime = Now;
        ShowMessage(false, TEXT("THE DOOR IS LOCKED"), FString::Printf(TEXT("DEFEAT GENERATION %d TO OPEN IT"), GenerationsToUnlock), 2.f);
    }
    return false;
}

void AHouseDoor::ForceOpen()
{
    if (!bOpen)
    {
        bOpen = true;
        BP_OnOpened();
    }
}

bool AHouseDoor::IsUnlocked() const
{
    if (GenerationsToUnlock <= 0)
    {
        return true;
    }
    TActorIterator<AFlySpawner> It(GetWorld());
    if (!It)
    {
        return true;   // no flies in this level: nothing to wait for
    }
    return It->GetGenerationsCleared() >= GenerationsToUnlock;
}

int32 AHouseDoor::GetSide(const FVector& WorldPoint) const
{
    const float Distance = GetWallDistance(WorldPoint);
    const float Edge = WallThickness * 0.5f + DoorSideMargin;
    return Distance > Edge ? 1 : (Distance < -Edge ? -1 : 0);
}

FVector AHouseDoor::GetPassPoint(int32 Side) const
{
    const float Out = Side == 0 ? 0.f : (Side > 0 ? 1.f : -1.f) * (WallThickness * 0.5f + FlyLineUpDistance);
    return GetActorTransform().TransformPosition(FVector(WallMiddle + Out, DoorWidth * 0.5f, FlyCrossingHeight));
}

float AHouseDoor::GetWallDistance(const FVector& WorldPoint) const
{
    return static_cast<float>(GetActorTransform().InverseTransformPosition(WorldPoint).X) - WallMiddle;
}

void AHouseDoor::ShowMessage(bool bGood, const FString& Title, const FString& Subtitle, float Seconds) const
{
    if (ACombatPlayerController* PlayerController = Cast<ACombatPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
    {
        PlayerController->ShowHouseMessage(bGood ? FlyGameHUDStyle::EAnnouncement::Win : FlyGameHUDStyle::EAnnouncement::EggsLaid,
            Title, Subtitle, Seconds);
    }
}
