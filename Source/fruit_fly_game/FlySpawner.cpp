// FlySpawner.cpp

#include "FlySpawner.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

AFlySpawner::AFlySpawner()
{
    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;
}

void AFlySpawner::BeginPlay()
{
    Super::BeginPlay();

    if (bSpawnOnStart)
    {
        SpawnFlies();
    }
}

TArray<AFlyBase*> AFlySpawner::SpawnFlies()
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

    for (int32 i = 0; i < Count; ++i)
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
