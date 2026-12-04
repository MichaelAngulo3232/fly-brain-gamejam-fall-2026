// FlySpawner.cpp

#include "FlySpawner.h"
#include "FlyHouseSubsystem.h"
#include "FlySpawnPoint.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** Fly.WhereAreTheFlies: logs every live fly and draws a red line to it from the banana for 10 seconds */
    void SpawnerListFlies(UWorld* World)
    {
        if (!World)
        {
            return;
        }
        const APawn* Banana = UGameplayStatics::GetPlayerPawn(World, 0);
        int32 Alive = 0;
        for (TActorIterator<AFlyBase> It(World); It; ++It)
        {
            if (It->IsDead())
            {
                continue;
            }
            ++Alive;
            const FVector Where = It->GetActorLocation();
            UE_LOG(LogTemp, Display, TEXT("Fly.WhereAreTheFlies: %s at %s, %.0f cm from the banana"),
                *It->GetName(), *Where.ToCompactString(), Banana ? FVector::Dist(Where, Banana->GetActorLocation()) : -1.0);
            if (Banana)
            {
                DrawDebugLine(World, Banana->GetActorLocation(), Where, FColor::Red, false, 10.f, 0, 3.f);
            }
        }
        UE_LOG(LogTemp, Display, TEXT("Fly.WhereAreTheFlies: %d alive"), Alive);
    }

    FAutoConsoleCommandWithWorld SpawnerListFliesCommand(
        TEXT("Fly.WhereAreTheFlies"),
        TEXT("Logs every live fly and draws a red line to it from the banana for 10 seconds."),
        FConsoleCommandWithWorldDelegate::CreateStatic(&SpawnerListFlies));

    /** Fly.SpawnBoss: the first spawner sends its boss right now (for testing) */
    void SpawnerSpawnBoss(UWorld* World)
    {
        TActorIterator<AFlySpawner> It(World);
        if (!It)
        {
            UE_LOG(LogTemp, Warning, TEXT("Fly.SpawnBoss: no FlySpawner in this level"));
            return;
        }
        if (It->SpawnBossNow())
        {
            UE_LOG(LogTemp, Display, TEXT("Fly.SpawnBoss: the boss is out"));
        }
    }

    FAutoConsoleCommandWithWorld SpawnerSpawnBossCommand(
        TEXT("Fly.SpawnBoss"),
        TEXT("The level's FlySpawner sends its boss right now (it joins the current generation)."),
        FConsoleCommandWithWorldDelegate::CreateStatic(&SpawnerSpawnBoss));
}

AFlySpawner::AFlySpawner()
{
    PrimaryActorTick.bCanEverTick = true;   // checks each frame if the generation is dead or full

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    // the team's sniffer and dodger (hard references, so a packaged game always has them)
    static ConstructorHelpers::FClassFinder<AFlyBase> SnifferBlueprint(TEXT("/Game/FlyGame/Flies/BP_SnifferFly"));
    static ConstructorHelpers::FClassFinder<AFlyBase> DodgerBlueprint(TEXT("/Game/FlyGame/Flies/BP_DodgerFly"));
    if (SnifferBlueprint.Succeeded())
    {
        SnifferClass = SnifferBlueprint.Class;
    }
    if (DodgerBlueprint.Succeeded())
    {
        DodgerClass = DodgerBlueprint.Class;
    }

    // the lineup (see Generation Plans in the header for why)
    FFlyGenerationPlan Kitchen;
    Kitchen.Sniffers = 6;
    FFlyGenerationPlan LivingRoom;
    LivingRoom.Sniffers = 4;
    LivingRoom.Dodgers = 6;
    FFlyGenerationPlan Pantry;
    Pantry.Sniffers = 3;
    Pantry.Dodgers = 3;
    GenerationPlans = { Kitchen, LivingRoom, Pantry };
}

void AFlySpawner::BeginPlay()
{
    Super::BeginPlay();

    if (bSpawnOnStart)
    {
        StartGenerations();
    }
}

void AFlySpawner::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // the next generation is waiting for the door into its room: send it once the door opens
    if (bWaitingForRoom)
    {
        RoomCheckTimer -= DeltaTime;
        if (RoomCheckTimer <= 0.f)
        {
            RoomCheckTimer = 0.25f;
            const AFlySpawnPoint* Point = WaitingPoint.Get();
            if (!Point || Point->IsRoomOpen())
            {
                bWaitingForRoom = false;
                bWaitingForNext = true;
                GetWorldTimerManager().SetTimer(NextGenerationTimer, this, &AFlySpawner::StartNextGeneration,
                    FMath::Max(RoomOpenDelay, 0.01f), false);
            }
        }
        return;
    }

    if (Generation == 0 || bWaitingForNext)
    {
        return;
    }

    // forget the dead
    AliveFlies.RemoveAll([](const TWeakObjectPtr<AFlyBase>& Fly) { return !Fly.IsValid() || Fly->IsDead(); });

    // twice a second: bring back flies that got stuck or flew out of reach
    LostCheckTimer += DeltaTime;
    if (LostCheckTimer >= 0.5f)
    {
        RescueLostFlies(LostCheckTimer);
        LostCheckTimer = 0.f;
    }

    // a generation that eats until it's full lays eggs in the banana: the next one is bigger.
    // not on the last generation, there's no next one for the eggs to hatch into
    if (!bEggsLaidThisGeneration && Generation < NumGenerations && AliveFlies.Num() > 0 && GetSwarmHunger() <= FullHunger)
    {
        bEggsLaidThisGeneration = true;
        EggFlies += FliesFromEggs;
        BP_OnEggsLaid(FliesFromEggs);
        OnEggsLaid.Broadcast(FliesFromEggs);
    }

    // whole generation dead: the next one comes after a short break
    if (AliveFlies.Num() == 0)
    {
        bWaitingForNext = true;
        GetWorldTimerManager().SetTimer(NextGenerationTimer, this, &AFlySpawner::StartNextGeneration,
            FMath::Max(TimeBetweenGenerations, 0.01f), false);
    }
}

void AFlySpawner::StartGenerations()
{
    GetWorldTimerManager().ClearTimer(NextGenerationTimer);
    Generation = 0;
    EggFlies = 0;
    bAllCleared = false;
    bWaitingForRoom = false;
    WaitingPoint.Reset();
    GenerationPoint.Reset();
    Boss.Reset();
    SetActorTickEnabled(true);
    StartNextGeneration();
}

void AFlySpawner::RescueLostFlies(float CheckSeconds)
{
    const APawn* Banana = UGameplayStatics::GetPlayerPawn(this, 0);
    for (const TWeakObjectPtr<AFlyBase>& FlyPtr : AliveFlies)
    {
        AFlyBase* Fly = FlyPtr.Get();
        if (!Fly || Fly->IsDead())
        {
            continue;
        }

        FFlyWatch& Watch = FlyWatch.FindOrAdd(FlyPtr);
        const FVector Here = Fly->GetActorLocation();
        Watch.StillSeconds = FVector::Dist(Here, Watch.LastLocation) < 30.0 ? Watch.StillSeconds + CheckSeconds : 0.f;
        Watch.LastLocation = Here;
        const bool bFar = Banana && FVector::Dist(Here, Banana->GetActorLocation()) > LostDistance;
        Watch.FarSeconds = bFar ? Watch.FarSeconds + CheckSeconds : 0.f;

        if (Watch.StillSeconds >= StuckSeconds || Watch.FarSeconds >= LostSeconds)
        {
            UE_LOG(LogTemp, Warning, TEXT("%s: %s was %s, putting it back near the spawner"), *GetName(), *Fly->GetName(),
                Watch.StillSeconds >= StuckSeconds ? TEXT("stuck") : TEXT("lost far from the banana"));
            // back in the middle of the banana's room, or where this generation came from
            const FVector Home = GetSpawnCenter();
            FVector Spot = Home + FMath::VRand() * FMath::FRandRange(0.f, GetSpawnSpread());
            FVector RoomSpot;
            const UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this);
            if (House && Banana && House->FindRescueSpot(Home, Banana->GetActorLocation(), RoomSpot))
            {
                Spot = RoomSpot + FMath::VRand() * FMath::FRandRange(0.f, 150.f);
            }
            else if (House)
            {
                Spot = House->KeepOnSide(Home, Spot);   // not through the wall into the next room
            }
            Fly->TeleportTo(Spot, Fly->GetActorRotation());   // nudges it out of anything it would land inside
            Watch = FFlyWatch();
            Watch.LastLocation = Fly->GetActorLocation();
        }
    }
}

void AFlySpawner::StartNextGeneration()
{
    bWaitingForNext = false;
    FlyWatch.Reset();

    // that was the last one: won
    if (Generation >= NumGenerations)
    {
        bAllCleared = true;
        SetActorTickEnabled(false);
        BP_OnAllGenerationsCleared();
        OnAllGenerationsCleared.Broadcast();
        return;
    }

    if (!FlyClass && !(GenerationPlans.Num() > 0 && (SnifferClass || DodgerClass)))
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: set Fly Class in its Details panel"), *GetName());
        SetActorTickEnabled(false);
        return;
    }

    // the next generation's room has to be open first (its spawn point says which door)
    AFlySpawnPoint* Point = FindPoint(Generation + 1);
    if (Point && !Point->IsRoomOpen())
    {
        bWaitingForRoom = true;
        WaitingPoint = Point;
        RoomCheckTimer = 0.f;
        SetActorTickEnabled(true);
        return;
    }
    GenerationPoint = Point;

    ++Generation;
    TArray<AFlyBase*> NewFlies;
    if (GenerationPlans.Num() > 0)
    {
        // this generation's lineup (past the end of the list: the last one). egg hatchlings are sniffers
        const FFlyGenerationPlan& Plan = GenerationPlans[FMath::Min(Generation, GenerationPlans.Num()) - 1];
        NewFlies = SpawnBatch(Plan.Sniffers + EggFlies, GetSnifferClass());
        NewFlies.Append(SpawnBatch(Plan.Dodgers, GetDodgerClass()));
    }
    else
    {
        NewFlies = SpawnBatch(Count + ExtraFliesPerGeneration * (Generation - 1) + EggFlies);
    }
    EggFlies = 0;
    bEggsLaidThisGeneration = false;

    AliveFlies.Reset();
    for (AFlyBase* Fly : NewFlies)
    {
        AliveFlies.Add(TWeakObjectPtr<AFlyBase>(Fly));
    }

    GenerationSize = AliveFlies.Num();
    BP_OnGenerationStarted(Generation, AliveFlies.Num());
    OnGenerationStarted.Broadcast(Generation, AliveFlies.Num());

    // the boss joins its generation (it counts as one of the flies to kill)
    if (BossFlyClass && Generation == FMath::Min(BossGeneration, NumGenerations))
    {
        SpawnBossNow();
    }
}

AFlyBase* AFlySpawner::SpawnBossNow()
{
    if (!BossFlyClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: set Boss Fly Class in its Details panel (Spawner|Boss)"), *GetName());
        return nullptr;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    const FRotator Facing(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
    const AFlySpawnPoint* BossPoint = FindPoint(FMath::Max(Generation, 1));
    const FVector BossSpot = BossPoint ? BossPoint->GetBossSpot() : GetActorLocation();
    AFlyBase* NewBoss = GetWorld()->SpawnActor<AFlyBase>(BossFlyClass, BossSpot, Facing, Params);
    if (!NewBoss)
    {
        return nullptr;
    }
    Boss = NewBoss;
    if (Generation > 0)
    {
        AliveFlies.Add(TWeakObjectPtr<AFlyBase>(NewBoss));
        GenerationSize = FMath::Max(GenerationSize, 0) + 1;
    }
    BP_OnBossArrived(NewBoss);
    OnBossArrived.Broadcast(NewBoss);
    return NewBoss;
}

void AFlySpawner::AdoptFlies(const TArray<AFlyBase*>& Flies)
{
    if (bAllCleared || Generation == 0)
    {
        return;   // won already (or not started): they're extra
    }

    // the generation had just died: it isn't over after all, hold the next one back until these are dead
    if (bWaitingForNext)
    {
        GetWorldTimerManager().ClearTimer(NextGenerationTimer);
        bWaitingForNext = false;
    }
    if (bWaitingForRoom)
    {
        bWaitingForRoom = false;
        WaitingPoint.Reset();
    }

    for (AFlyBase* Fly : Flies)
    {
        if (IsValid(Fly) && !Fly->IsDead() && !AliveFlies.Contains(TWeakObjectPtr<AFlyBase>(Fly)))
        {
            AliveFlies.Add(TWeakObjectPtr<AFlyBase>(Fly));
            ++GenerationSize;   // the kill counter counts them too
        }
    }
}

int32 AFlySpawner::GetGenerationsCleared() const
{
    if (bAllCleared)
    {
        return NumGenerations;
    }
    return FMath::Max((bWaitingForNext || bWaitingForRoom) ? Generation : Generation - 1, 0);
}

AFlySpawnPoint* AFlySpawner::FindPoint(int32 ForGeneration) const
{
    for (TActorIterator<AFlySpawnPoint> It(GetWorld()); It; ++It)
    {
        if (It->GetGeneration() == ForGeneration)
        {
            return *It;
        }
    }
    return nullptr;
}

FVector AFlySpawner::GetSpawnCenter() const
{
    const AFlySpawnPoint* Point = GenerationPoint.Get();
    return Point ? Point->GetActorLocation() : GetActorLocation();
}

float AFlySpawner::GetSpawnSpread() const
{
    const AFlySpawnPoint* Point = GenerationPoint.Get();
    return Point ? Point->GetRadius() : SpawnRadius;
}

float AFlySpawner::GetSwarmHunger() const
{
    float Total = 0.f;
    int32 Alive = 0;
    for (const TWeakObjectPtr<AFlyBase>& Fly : AliveFlies)
    {
        if (Fly.IsValid() && !Fly->IsDead())
        {
            Total += Fly->GetHunger();
            ++Alive;
        }
    }
    return Alive > 0 ? Total / Alive : 1.f;
}

TArray<AFlyBase*> AFlySpawner::SpawnFlies()
{
    return SpawnBatch(Count);
}

TSubclassOf<AFlyBase> AFlySpawner::GetSnifferClass() const
{
    return SnifferClass ? SnifferClass : FlyClass;
}

TSubclassOf<AFlyBase> AFlySpawner::GetDodgerClass() const
{
    if (DodgerClass)
    {
        return DodgerClass;
    }
    return OtherFlyClass ? OtherFlyClass : FlyClass;
}

TArray<AFlyBase*> AFlySpawner::SpawnBatch(int32 HowMany, TSubclassOf<AFlyBase> OnlyKind)
{
    TArray<AFlyBase*> Spawned;
    if (HowMany <= 0)
    {
        return Spawned;
    }

    if (!OnlyKind && !FlyClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: set Fly Class in its Details panel"), *GetName());
        return Spawned;
    }

    // if a spot is blocked, nudge the fly over instead of skipping it
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    const UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this);

    for (int32 i = 0; i < HowMany; ++i)
    {
        // random spot inside a ball around this generation's spawn point, facing a random way (kept in its room)
        const FVector Center = GetSpawnCenter();
        FVector Location = Center + FMath::VRand() * FMath::FRandRange(0.f, GetSpawnSpread());
        if (House)
        {
            Location = House->KeepOnSide(Center, Location);
        }
        const FRotator Rotation(0.f, FMath::FRandRange(0.f, 360.f), 0.f);

        // one kind, or some of the batch can be the other kind of fly
        TSubclassOf<AFlyBase> Kind = OnlyKind;
        if (!Kind)
        {
            Kind = (OtherFlyClass && FMath::FRand() < OtherFlyShare) ? OtherFlyClass : FlyClass;
        }

        if (AFlyBase* Fly = GetWorld()->SpawnActor<AFlyBase>(Kind, Location, Rotation, Params))
        {
            Spawned.Add(Fly);
        }
    }

    return Spawned;
}
