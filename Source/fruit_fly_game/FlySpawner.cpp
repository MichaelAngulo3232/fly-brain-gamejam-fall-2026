// FlySpawner.cpp

#include "FlySpawner.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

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
}

AFlySpawner::AFlySpawner()
{
    PrimaryActorTick.bCanEverTick = true;   // checks each frame if the generation is dead or full

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;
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
            const FVector Spot = GetActorLocation() + FMath::VRand() * FMath::FRandRange(0.f, SpawnRadius);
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
        SetActorTickEnabled(false);
        BP_OnAllGenerationsCleared();
        OnAllGenerationsCleared.Broadcast();
        return;
    }

    if (!FlyClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: set Fly Class in its Details panel"), *GetName());
        SetActorTickEnabled(false);
        return;
    }

    ++Generation;
    const int32 HowMany = Count + ExtraFliesPerGeneration * (Generation - 1) + EggFlies;
    EggFlies = 0;
    bEggsLaidThisGeneration = false;

    AliveFlies.Reset();
    for (AFlyBase* Fly : SpawnBatch(HowMany))
    {
        AliveFlies.Add(TWeakObjectPtr<AFlyBase>(Fly));
    }
    GenerationSize = AliveFlies.Num();

    BP_OnGenerationStarted(Generation, AliveFlies.Num());
    OnGenerationStarted.Broadcast(Generation, AliveFlies.Num());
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

TArray<AFlyBase*> AFlySpawner::SpawnBatch(int32 HowMany)
{
    TArray<AFlyBase*> Spawned;

    if (!FlyClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: set Fly Class in its Details panel"), *GetName());
        return Spawned;
    }

    // if a spot is blocked, nudge the fly over instead of skipping it
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    for (int32 i = 0; i < HowMany; ++i)
    {
        // random spot inside a ball around the spawner, facing a random way
        const FVector Location = GetActorLocation() + FMath::VRand() * FMath::FRandRange(0.f, SpawnRadius);
        const FRotator Rotation(0.f, FMath::FRandRange(0.f, 360.f), 0.f);

        // some of the batch can be the other kind of fly
        const TSubclassOf<AFlyBase> Kind = (OtherFlyClass && FMath::FRand() < OtherFlyShare) ? OtherFlyClass : FlyClass;

        if (AFlyBase* Fly = GetWorld()->SpawnActor<AFlyBase>(Kind, Location, Rotation, Params))
        {
            Spawned.Add(Fly);
        }
    }

    return Spawned;
}
