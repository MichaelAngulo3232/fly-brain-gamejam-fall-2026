// BananaCross.cpp

#include "BananaCross.h"
#include "CombatPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FlyBase.h"
#include "FlyGameHUDStyle.h"
#include "FlyHouseSubsystem.h"
#include "FlySpawner.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    // the fly Blueprints, if the properties weren't filled in
    const TCHAR* CrossSnifferPath = TEXT("/Game/FlyGame/Flies/BP_SnifferFly.BP_SnifferFly_C");
    const TCHAR* CrossDodgerPath = TEXT("/Game/FlyGame/Flies/BP_DodgerFly.BP_DodgerFly_C");

    // SM_BananaCross is 380 cm tall: the flies come out around its middle
    constexpr float CrossMiddleHeight = 190.f;

    // light enough for the banana to push around once it's on the floor
    constexpr float CrossMassKg = 30.f;
}

ABananaCross::ABananaCross()
{
    PrimaryActorTick.bCanEverTick = true;   // lets the flies out one by one

    Cross = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cross"));
    Cross->SetMobility(EComponentMobility::Movable);
    Cross->SetCollisionProfileName(TEXT("BlockAllDynamic"));   // the banana bumps it, the hook and swings hit it
    RootComponent = Cross;
}

void ABananaCross::BeginPlay()
{
    Super::BeginPlay();

    // its front (the banana side) faces local -Y, away from the wall
    OutFromWall = -GetActorRightVector();
    FlySpot = GetActorLocation() + FVector::UpVector * CrossMiddleHeight + OutFromWall * OutFromWallDistance;
}

void ABananaCross::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
    bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
    Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

    if (!bFallen && Other && (Other == UGameplayStatics::GetPlayerPawn(this, 0) || Other->GetClass()->GetName().Contains(KnockerKeyword)))
    {
        Knock();
    }
}

void ABananaCross::ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse)
{
    Knock();
}

void ABananaCross::Knock()
{
    if (bFallen)
    {
        return;
    }
    bFallen = true;

    // off the wall: a shove away from it, a bit up, and a tumble
    Cross->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);   // lying around, it shouldn't shove the camera
    Cross->SetUseCCD(true);                                          // fast and thin: don't let it fall through the floor
    Cross->SetMassOverrideInKg(NAME_None, CrossMassKg, true);
    Cross->SetSimulatePhysics(true);
    Cross->SetAngularDamping(0.6f);
    Cross->AddImpulse(OutFromWall * KnockSpeed + FVector::UpVector * 80.f, NAME_None, true);
    Cross->AddAngularImpulseInDegrees(GetActorForwardVector() * FMath::FRandRange(-160.f, 160.f) + OutFromWall * 60.f, NAME_None, true);

    bSpawning = FlyCount > 0;
    SpawnTimer = FirstFlyDelay;
    BP_OnFell();
}

void ABananaCross::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!bSpawning)
    {
        return;
    }
    SpawnTimer -= DeltaTime;
    while (bSpawning && SpawnTimer <= 0.f)
    {
        SpawnNextFly();
        SpawnTimer += FlyEvery;
    }
}

TSubclassOf<AFlyBase> ABananaCross::GetKind(bool bSniffer) const
{
    TSubclassOf<AFlyBase> Kind = bSniffer ? SnifferClass : DodgerClass;
    if (!Kind)
    {
        Kind = LoadClass<AFlyBase>(nullptr, bSniffer ? CrossSnifferPath : CrossDodgerPath);
    }
    return Kind;
}

void ABananaCross::SpawnNextFly()
{
    if (SpawnedSoFar >= FlyCount)
    {
        bSpawning = false;
        return;
    }

    // every other one a sniffer, so it's half and half (an odd one out is a sniffer). if one kind is missing, the other
    const bool bWantSniffer = SpawnedSoFar % 2 == 0;
    TSubclassOf<AFlyBase> Kind = GetKind(bWantSniffer);
    bool bSniffer = bWantSniffer;
    if (!Kind)
    {
        Kind = GetKind(!bWantSniffer);
        bSniffer = !bWantSniffer;
    }
    ++SpawnedSoFar;
    if (!Kind)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: no fly Blueprints found (set Sniffer Class and Dodger Class), no flies come out"), *GetName());
        bSpawning = false;
        return;
    }

    // a random spot around the hole, kept on the kitchen side of the wall
    FVector Spot = FlySpot + FMath::VRand() * FMath::FRandRange(0.f, FlySpread);
    if (const UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this))
    {
        Spot = House->KeepOnSide(FlySpot, Spot);
    }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    AFlyBase* Fly = GetWorld()->SpawnActor<AFlyBase>(Kind, Spot, OutFromWall.Rotation(), Params);
    if (!Fly)
    {
        return;
    }
    (bSniffer ? SniffersOut : DodgersOut) += 1;

    // they count as part of this generation
    TActorIterator<AFlySpawner> SpawnerIt(GetWorld());
    if (SpawnerIt)
    {
        SpawnerIt->AdoptFlies({ Fly });
    }

    // the first one out: tell the player what they did
    if (SniffersOut + DodgersOut == 1)
    {
        if (ACombatPlayerController* PlayerController = Cast<ACombatPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
        {
            const int32 Sniffers = (FlyCount + 1) / 2;
            const bool bBothKinds = GetKind(true) && GetKind(false);
            PlayerController->ShowHouseMessage(FlyGameHUDStyle::EAnnouncement::EggsLaid, TEXT("THE CROSS FELL!"),
                bBothKinds ? FString::Printf(TEXT("%d FLIES CAME OUT: %d SNIFFERS, %d DODGERS"), FlyCount, Sniffers, FlyCount - Sniffers)
                           : FString::Printf(TEXT("%d FLIES CAME OUT"), FlyCount), 3.f);
        }
    }
}
