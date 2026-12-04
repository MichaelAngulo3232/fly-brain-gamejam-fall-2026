// KitchenFridge.cpp

#include "KitchenFridge.h"
#include "CombatCharacter.h"
#include "CombatPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FlyBase.h"
#include "FlyGameHUDStyle.h"
#include "FlyHouseSubsystem.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    struct FFridgeWallBox
    {
        const TCHAR* Name;
        FVector Center;     // cm, fridge space: bottom center, the door side is -Y
        FVector HalfSize;
    };

    // measured off SM_FridgeBody (Blender meters x 100, Blender +Y = Unreal -Y)
    const FFridgeWallBox FridgeWallBoxes[] = {
        { TEXT("Wall_Left"),     FVector(-370.0,    0.0,  915.0), FVector(  5.0, 350.0, 885.0) },
        { TEXT("Wall_Right"),    FVector( 370.0,    0.0,  915.0), FVector(  5.0, 350.0, 885.0) },
        { TEXT("Wall_Back"),     FVector(   0.0,  345.0,  915.0), FVector(375.0,   5.0, 885.0) },
        { TEXT("Wall_Top"),      FVector(   0.0,    0.0, 1795.0), FVector(375.0, 350.0,   5.0) },
        { TEXT("Wall_Freezer"),  FVector(   0.0,  -40.0,  300.0), FVector(375.0, 390.0, 300.0) },   // toe kick, freezer, drawer front
        { TEXT("Wall_Floor"),    FVector(   0.0,   -5.0,  610.0), FVector(365.0, 345.0,  10.0) },
        { TEXT("Wall_Crisper"),  FVector(   0.0,   35.0,  685.0), FVector(345.0, 295.0,  65.0) },
        { TEXT("Wall_Shelf1"),   FVector(   0.0,   40.0,  937.0), FVector(360.0, 295.0,   7.0) },
        { TEXT("Wall_Shelf2"),   FVector(   0.0,   40.0, 1267.0), FVector(360.0, 295.0,   7.0) },
        { TEXT("Wall_Shelf3"),   FVector(   0.0,   40.0, 1547.0), FVector(360.0, 295.0,   7.0) },
        { TEXT("Wall_Pickles"),  FVector(  40.0,  100.0, 1022.0), FVector( 57.0,  57.0,  78.0) },
        { TEXT("Wall_LemonA"),   FVector( 160.0,  -20.0,  977.0), FVector( 45.0,  33.0,  33.0) },
        { TEXT("Wall_LemonB"),   FVector( 230.0,   60.0,  977.0), FVector( 45.0,  33.0,  33.0) },
        { TEXT("Wall_Milk"),     FVector(-220.0,  120.0, 1404.0), FVector( 51.0,  51.0, 130.0) },
        { TEXT("Wall_Vinegar"),  FVector( 120.0,  150.0, 1663.0), FVector( 38.0,  38.0, 110.0) },
    };

    // the part with the shelves: inside the walls, above the fridge floor, behind the door
    const FVector FridgeInsideMin(-360.0, -350.0, 620.0);
    const FVector FridgeInsideMax(360.0, 335.0, 1785.0);

    // the door, shut: from the hinge it runs 744 cm along -X, its bins stick in to y -267, it spans z 600 to 1780
    constexpr float FridgeDoorLength = 747.f;
    constexpr float FridgeDoorInnerY = -267.f;
    constexpr float FridgeDoorBottom = 600.f;
    constexpr float FridgeDoorTop = 1780.f;

    // where flies wait, in fridge space (in front of the door, at shelf height)
    constexpr float FridgeFrontY = -350.f;
    constexpr float FridgeHuddleHeight = 1150.f;

    // the banana walking toward the shut door from inside for this long pushes it open
    constexpr float FridgePushOpenSeconds = 0.15f;

    // the door counts as shut below this angle
    constexpr float FridgeShutAngle = 3.f;

    // the "shut in the fridge" message comes at most this often
    constexpr double FridgeColdMessageEvery = 25.0;
}

AKitchenFridge::AKitchenFridge()
{
    PrimaryActorTick.bCanEverTick = true;   // the door animates in Tick
    Tags.Add(FName(TEXT("Grapple")));       // BP_Grapple only sticks to things tagged Grapple

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Root->SetMobility(EComponentMobility::Movable);
    RootComponent = Root;

    // the mesh is for looks: its one big collision box would keep the banana out. the Walls boxes do collision
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(Root);
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    // front right corner of the fridge, where the door is hinged (the front faces -Y)
    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
    Hinge->SetupAttachment(Root);
    Hinge->SetMobility(EComponentMobility::Movable);
    Hinge->SetRelativeLocation(FVector(375.f, -390.f, 600.f));

    Door = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Door"));
    Door->SetupAttachment(Hinge);
    Door->SetMobility(EComponentMobility::Movable);

    InsideLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("InsideLight"));
    InsideLight->SetupAttachment(Root);
    InsideLight->SetMobility(EComponentMobility::Movable);
    InsideLight->SetRelativeLocation(FVector(0.f, -50.f, 1680.f));
    InsideLight->SetLightColor(FLinearColor(0.80f, 0.90f, 1.0f));
    InsideLight->SetAttenuationRadius(1400.f);
    InsideLight->SetVisibility(false);

    for (const FFridgeWallBox& Spec : FridgeWallBoxes)
    {
        UBoxComponent* WallBox = CreateDefaultSubobject<UBoxComponent>(Spec.Name);
        WallBox->SetupAttachment(Root);
        WallBox->SetMobility(EComponentMobility::Movable);
        WallBox->SetRelativeLocation(Spec.Center);
        WallBox->InitBoxExtent(Spec.HalfSize);
        WallBox->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        WallBox->SetGenerateOverlapEvents(false);
        WallBox->SetCanEverAffectNavigation(false);
        Walls.Add(WallBox);
    }
}

void AKitchenFridge::BeginPlay()
{
    Super::BeginPlay();

    if (UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this))
    {
        House->AddFridge(this);   // so flies know when the banana is hiding in here
    }
}

void AKitchenFridge::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    bBananaInside = Player && IsInside(Player->GetActorLocation());
    const double Now = GetWorld()->GetTimeSeconds();

    // cold healing: the banana un-ripens a little while it stands in here
    if (bBananaInside && ColdHealPerSecond > 0.f)
    {
        if (ACombatCharacter* Banana = Cast<ACombatCharacter>(Player))
        {
            Banana->ApplyHealing(Banana->GetMaxHP() * ColdHealPerSecond * DeltaTime, this);
        }
    }

    // walking toward the shut door from inside pushes it open
    if (bBananaInside && !bOpen)
    {
        const FVector Push = GetActorTransform().InverseTransformVectorNoScale(Player->GetLastMovementInputVector());
        PushingOutFor = Push.Y < -0.5 ? PushingOutFor + DeltaTime : 0.f;
        if (PushingOutFor >= FridgePushOpenSeconds)
        {
            Open();
        }
    }
    else
    {
        PushingOutFor = 0.f;
    }

    // the door shuts by itself, but never on the banana: it waits until the banana is out of its way
    const bool bBlocked = IsInDoorsWay(Player);
    if (bOpen)
    {
        TimeOpen += DeltaTime;
        JammedFor = FMath::Max(JammedFor - DeltaTime, 0.f);
        const float CloseAfter = bBananaInside ? InsideCloseDelay : AutoCloseDelay;
        if (CloseAfter > 0.f && TimeOpen >= CloseAfter && JammedFor <= 0.f && !bBlocked)
        {
            Close();
        }
    }
    else if (bBlocked && DoorAngle > FridgeShutAngle)
    {
        Open();   // the banana stepped into the door while it was swinging shut: back open, like a safety sensor
    }

    // hidden: inside with the door all the way shut
    const bool bNowHidden = bBananaInside && !bOpen && DoorAngle < FridgeShutAngle;
    if (bNowHidden != bHidden)
    {
        bHidden = bNowHidden;
        HiddenBanana = bHidden ? Player : nullptr;
        HiddenFor = 0.f;
        bRattling = false;
        FliesOutside = 0;
        FlyCountTimer = 0.f;
        if (bHidden && Now - LastColdMessageTime > FridgeColdMessageEvery)
        {
            LastColdMessageTime = Now;
            ShowMessage(true, TEXT("SHUT IN THE FRIDGE"), TEXT("THE COLD SLOWS YOUR RIPENING. DON'T STAY TOO LONG"), 3.f);
        }
    }

    // the flies wait outside. the pry clock only runs while at least one is there
    if (bHidden)
    {
        FlyCountTimer -= DeltaTime;
        if (FlyCountTimer <= 0.f)
        {
            FlyCountTimer = 0.25f;
            FliesOutside = 0;
            const FVector Huddle = GetHuddlePoint();
            for (TActorIterator<AFlyBase> It(GetWorld()); It; ++It)
            {
                const FVector FlySpot = It->GetActorLocation();
                if (!It->IsDead() && !IsInside(FlySpot) && FVector::DistSquared(FlySpot, Huddle) < FMath::Square(HuddleRadius))
                {
                    ++FliesOutside;
                }
            }
        }
        if (FliesOutside > 0)
        {
            HiddenFor += DeltaTime;
        }
        if (!bRattling && HiddenFor >= PryOpenAfter - RattleTime)
        {
            bRattling = true;
            ShowMessage(false, TEXT("THE FLIES ARE AT THE DOOR"),
                FliesOutside == 1 ? FString(TEXT("ONE IS PRYING IT OPEN")) : FString::Printf(TEXT("%d OF THEM ARE PRYING IT OPEN"), FliesOutside),
                FMath::Max(RattleTime, 1.5f));
        }
        if (HiddenFor >= PryOpenAfter)
        {
            PriedOpen();
        }
    }

    // swing the door toward open or shut (pried open: it bursts open)
    const float Target = bOpen ? OpenAngle : 0.f;
    DoorAngle = FMath::FInterpTo(DoorAngle, Target, DeltaTime, JammedFor > 0.f ? DoorSpeed * 3.f : DoorSpeed);
    float ShownAngle = DoorAngle;
    if (bRattling && !bOpen)
    {
        // the flies crack it open a little, harder and harder
        const float Strength = FMath::Clamp((HiddenFor - (PryOpenAfter - RattleTime)) / FMath::Max(RattleTime, 0.01f), 0.f, 1.f);
        ShownAngle += FMath::Abs(FMath::Sin(static_cast<float>(Now) * 31.f)) * (1.f + 5.f * Strength);
    }
    Hinge->SetRelativeRotation(FRotator(0.f, ShownAngle, 0.f));   // + yaw swings the door out toward the room

    // the light: on while it's open, and while the banana's in there (so it can see)
    InsideLight->SetVisibility(bOpen || bBananaInside || DoorAngle > 1.f);
}

void AKitchenFridge::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
    bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
    Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

    if (!Other)
    {
        return;
    }
    if (Other->GetClass()->GetName().Contains(OpenerKeyword))
    {
        Open();   // the grapple hook
    }
    else if (MyComp == Door.Get() && Other == UGameplayStatics::GetPlayerPawn(this, 0))
    {
        Open();   // the banana walked into the door (from outside, or pushing out from inside)
    }
}

void AKitchenFridge::Open()
{
    TimeOpen = 0.f;   // grappling it again keeps it open longer
    if (bOpen)
    {
        return;
    }
    bOpen = true;
    InsideLight->SetVisibility(true);
    BP_OnOpened();
}

void AKitchenFridge::Close()
{
    if (!bOpen)
    {
        return;
    }
    bOpen = false;
    BP_OnClosed();
}

bool AKitchenFridge::IsInside(const FVector& WorldPoint) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(WorldPoint);
    return Local.X > FridgeInsideMin.X && Local.X < FridgeInsideMax.X
        && Local.Y > FridgeInsideMin.Y && Local.Y < FridgeInsideMax.Y
        && Local.Z > FridgeInsideMin.Z && Local.Z < FridgeInsideMax.Z;
}

FVector AKitchenFridge::GetHuddlePoint() const
{
    return GetActorTransform().TransformPosition(FVector(0.f, FridgeFrontY - HuddleDistance, FridgeHuddleHeight));
}

bool AKitchenFridge::IsInDoorsWay(const APawn* Banana) const
{
    if (!Banana)
    {
        return false;
    }
    float Radius = 40.f;
    float HalfHeight = 90.f;
    if (const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(Banana->GetRootComponent()))
    {
        Radius = Capsule->GetScaledCapsuleRadius();
        HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    }
    const FVector Local = GetActorTransform().InverseTransformPosition(Banana->GetActorLocation());

    // not at the door's height
    if (Local.Z + HalfHeight < FridgeDoorBottom || Local.Z - HalfHeight > FridgeDoorTop)
    {
        return false;
    }

    // the area the door sweeps through: in front of the shelves, within a door's length of the hinge
    const FVector HingeSpot = Hinge->GetRelativeLocation();
    const double FromHinge = FVector::Dist2D(Local, HingeSpot);
    return FromHinge < FridgeDoorLength + Radius
        && Local.Y - Radius < FridgeDoorInnerY
        && Local.X < HingeSpot.X + 140.0 + Radius;
}

void AKitchenFridge::PriedOpen()
{
    JammedFor = JamTime;
    HiddenFor = 0.f;
    bRattling = false;
    Open();
    ShowMessage(false, TEXT("THE FLIES PRIED IT OPEN!"), TEXT("GET OUT OF THE FRIDGE"), 2.5f);
    BP_OnPriedOpen();
}

void AKitchenFridge::ShowMessage(bool bCold, const FString& Title, const FString& Subtitle, float Seconds) const
{
    if (ACombatPlayerController* PlayerController = Cast<ACombatPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
    {
        PlayerController->ShowHouseMessage(bCold ? FlyGameHUDStyle::EAnnouncement::Cold : FlyGameHUDStyle::EAnnouncement::EggsLaid,
            Title, Subtitle, Seconds);
    }
}
