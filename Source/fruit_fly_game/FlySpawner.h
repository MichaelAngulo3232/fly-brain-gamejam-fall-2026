// FlySpawner: drop it in a level, it spawns a bunch of flies around itself.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlyBase.h"
#include "FlySpawner.generated.h"

/** spawns Count flies of one type around itself */
UCLASS()
class FRUIT_FLY_GAME_API AFlySpawner : public AActor
{
    GENERATED_BODY()

private:
    /** gives the spawner a spot in the level */
    UPROPERTY(VisibleAnywhere, Category = "Spawner")
    TObjectPtr<USceneComponent> Root;

protected:
    virtual void BeginPlay() override;

    /** which fly to spawn. pick a child blueprint, e.g. BP_ScriptedFly */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
    TSubclassOf<AFlyBase> FlyClass;

    /** how many */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner", meta = (ClampMin = "0"))
    int32 Count = 10;

    /** how far from the spawner they can appear */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner", meta = (ClampMin = "0", Units = "cm"))
    float SpawnRadius = 300.f;

    /** spawn as soon as the game starts. turn off if something else calls Spawn Flies */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
    bool bSpawnOnStart = true;

public:
    AFlySpawner();

    /** spawns Count flies now and returns them (bind their On Fly Died to count kills) */
    UFUNCTION(BlueprintCallable, Category = "Spawner")
    TArray<AFlyBase*> SpawnFlies();
};
