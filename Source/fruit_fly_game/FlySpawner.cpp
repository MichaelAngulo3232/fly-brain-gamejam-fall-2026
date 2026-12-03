// FlySpawner.cpp

#include "FlySpawner.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"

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

void AFlySpawner::StartNextGeneration()
{
    bWaitingForNext = false;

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

        if (AFlyBase* Fly = GetWorld()->SpawnActor<AFlyBase>(FlyClass, Location, Rotation, Params))
        {
            Spawned.Add(Fly);
        }
    }

    return Spawned;
}
