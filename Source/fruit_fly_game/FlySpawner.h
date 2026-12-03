// FlySpawner: drop it in a level. it sends the flies in generations: when one generation is all dead, the next one comes.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlyBase.h"
#include "FlySpawner.generated.h"

// C++ versions of the spawner's events, so the HUD can show its center messages
DECLARE_MULTICAST_DELEGATE_TwoParams(FFlyGenerationStartedEvent, int32 /*NewGeneration*/, int32 /*FlyCount*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FFlyEggsLaidEvent, int32 /*ExtraFliesNextGeneration*/);
DECLARE_MULTICAST_DELEGATE(FFlyGenerationsClearedEvent);

/** sends flies in generations around itself. a generation that eats until it's full lays eggs, so the next one is bigger */
UCLASS()
class FRUIT_FLY_GAME_API AFlySpawner : public AActor
{
    GENERATED_BODY()

private:
    /** gives the spawner a spot in the level */
    UPROPERTY(VisibleAnywhere, Category = "Spawner")
    TObjectPtr<USceneComponent> Root;

    /** flies of the current generation that are still alive */
    TArray<TWeakObjectPtr<AFlyBase>> AliveFlies;

    /** generation on the field now (0 = not started) */
    int32 Generation = 0;

    /** extra flies the next generation gets from eggs */
    int32 EggFlies = 0;

    /** true once this generation ate until it was full */
    bool bEggsLaidThisGeneration = false;

    /** true while waiting to send the next generation */
    bool bWaitingForNext = false;

    FTimerHandle NextGenerationTimer;

    /** spawns HowMany flies around the spawner */
    TArray<AFlyBase*> SpawnBatch(int32 HowMany);

    /** sends the next generation, or calls it won if that was the last one */
    void StartNextGeneration();

protected:
    virtual void BeginPlay() override;

    /** which fly to spawn. pick a child blueprint, e.g. BP_ScriptedFly */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
    TSubclassOf<AFlyBase> FlyClass;

    /** how many flies in generation 1 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner", meta = (ClampMin = "0"))
    int32 Count = 10;

    /** how far from the spawner they can appear */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner", meta = (ClampMin = "0", Units = "cm"))
    float SpawnRadius = 300.f;

    /** start generation 1 as soon as the game starts. turn off if something else calls Start Generations */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
    bool bSpawnOnStart = true;

    // ---- generations ----

    /** how many generations to beat. 1 = a single batch of flies */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations", meta = (ClampMin = "1"))
    int32 NumGenerations = 3;

    /** each generation brings this many more flies than the one before */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations", meta = (ClampMin = "0"))
    int32 ExtraFliesPerGeneration = 3;

    /** break between a generation dying and the next one arriving */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations", meta = (ClampMin = "0", Units = "s"))
    float TimeBetweenGenerations = 4.f;

    // ---- eggs ----

    /** when the swarm's hunger drops to this, it's full and lays eggs in the banana (0 to 1) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Eggs", meta = (ClampMin = "0", ClampMax = "1"))
    float FullHunger = 0.5f;

    /** extra flies the next generation gets when this one laid eggs */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Eggs", meta = (ClampMin = "0"))
    int32 FliesFromEggs = 5;

    // ---- blueprint events (for sounds and UI) ----

    /** a new generation arrived */
    UFUNCTION(BlueprintImplementableEvent, Category = "Spawner", meta = (DisplayName = "On Generation Started"))
    void BP_OnGenerationStarted(int32 NewGeneration, int32 FlyCount);

    /** the swarm ate until it was full and laid eggs: the next generation is bigger */
    UFUNCTION(BlueprintImplementableEvent, Category = "Spawner", meta = (DisplayName = "On Eggs Laid"))
    void BP_OnEggsLaid(int32 ExtraFliesNextGeneration);

    /** the last generation died: the player won */
    UFUNCTION(BlueprintImplementableEvent, Category = "Spawner", meta = (DisplayName = "On All Generations Cleared"))
    void BP_OnAllGenerationsCleared();

public:
    AFlySpawner();

    /** same as the Blueprint events above, for C++ (the HUD's center messages listen to these) */
    FFlyGenerationStartedEvent OnGenerationStarted;
    FFlyEggsLaidEvent OnEggsLaid;
    FFlyGenerationsClearedEvent OnAllGenerationsCleared;

    virtual void Tick(float DeltaTime) override;

    /** spawns Count flies now and returns them. doesn't count as a generation */
    UFUNCTION(BlueprintCallable, Category = "Spawner")
    TArray<AFlyBase*> SpawnFlies();

    /** starts over from generation 1 */
    UFUNCTION(BlueprintCallable, Category = "Spawner")
    void StartGenerations();

    /** generation on the field now (0 before the first one) */
    UFUNCTION(BlueprintPure, Category = "Spawner")
    int32 GetGeneration() const { return Generation; }

    /** how many generations there are in total */
    UFUNCTION(BlueprintPure, Category = "Spawner")
    int32 GetNumGenerations() const { return NumGenerations; }

    /** average hunger of the living flies: 1 = starving, 0 = stuffed. 1 when none are alive */
    UFUNCTION(BlueprintPure, Category = "Spawner")
    float GetSwarmHunger() const;
};
