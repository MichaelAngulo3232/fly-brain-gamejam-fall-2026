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
DECLARE_MULTICAST_DELEGATE_OneParam(FFlyBossArrivedEvent, AFlyBase* /*Boss*/);

class AFlySpawnPoint;

/** which flies one generation brings (the boss comes on top, see Boss Generation) */
USTRUCT(BlueprintType)
struct FFlyGenerationPlan
{
    GENERATED_BODY()

    /** sniffers (Sniffer Class): smell the banana and dive at it, bad at seeing swings coming. easy to hit, pushy */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generation", meta = (ClampMin = "0"))
    int32 Sniffers = 0;

    /** dodgers (Dodger Class): see swings coming and get out of the way. harder to hit */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generation", meta = (ClampMin = "0"))
    int32 Dodgers = 0;
};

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

    /** how many flies this generation started with (for the kill counter) */
    int32 GenerationSize = 0;

    /** true once this generation ate until it was full */
    bool bEggsLaidThisGeneration = false;

    /** true while waiting to send the next generation */
    bool bWaitingForNext = false;

    /** true once the last generation is dead (the player won) */
    bool bAllCleared = false;

    /** true while the next generation waits for the door into its room to open (see FlySpawnPoint) */
    bool bWaitingForRoom = false;
    float RoomCheckTimer = 0.f;
    TWeakObjectPtr<AFlySpawnPoint> WaitingPoint;

    /** where the current generation comes from (none = the spawner's own spot) */
    TWeakObjectPtr<AFlySpawnPoint> GenerationPoint;

    /** the level's spawn point for this generation (null = none) */
    AFlySpawnPoint* FindPoint(int32 ForGeneration) const;

    /** where this generation's flies appear, and how far they spread */
    FVector GetSpawnCenter() const;
    float GetSpawnSpread() const;

    /** the boss, once it's out */
    TWeakObjectPtr<AFlyBase> Boss;

    FTimerHandle NextGenerationTimer;

    /** lost-fly check: where each fly was last check, and for how long it's been still / far from the banana */
    struct FFlyWatch
    {
        FVector LastLocation = FVector::ZeroVector;
        float StillSeconds = 0.f;
        float FarSeconds = 0.f;
    };
    TMap<TWeakObjectPtr<AFlyBase>, FFlyWatch> FlyWatch;
    float LostCheckTimer = 0.f;

    /** puts flies that got lost (stuck inside furniture, or out of the room) back near the spawner,
     *  so a generation can always be finished. CheckSeconds = time since the last check */
    void RescueLostFlies(float CheckSeconds);

    /** spawns HowMany flies around the spawner: all of OnlyKind, or (null) Fly Class mixed with Other Fly Class */
    TArray<AFlyBase*> SpawnBatch(int32 HowMany, TSubclassOf<AFlyBase> OnlyKind = nullptr);

    /** the sniffer / dodger to spawn: Sniffer Class / Dodger Class, or Fly Class / Other Fly Class if they're empty */
    TSubclassOf<AFlyBase> GetSnifferClass() const;
    TSubclassOf<AFlyBase> GetDodgerClass() const;

    /** sends the next generation, or calls it won if that was the last one */
    void StartNextGeneration();

protected:
    virtual void BeginPlay() override;

    /** which fly to spawn. pick a child blueprint, e.g. BP_ScriptedFly */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
    TSubclassOf<AFlyBase> FlyClass;

    /** optional second kind of fly mixed into every batch (e.g. BP_SnifferFly). empty = only Fly Class */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
    TSubclassOf<AFlyBase> OtherFlyClass;

    /** how much of each batch is Other Fly Class (0.3 = about 3 in 10) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner", meta = (ClampMin = "0", ClampMax = "1"))
    float OtherFlyShare = 0.3f;

    /** how many flies in generation 1 (only used when Generation Plans is empty) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner", meta = (ClampMin = "0"))
    int32 Count = 10;

    /** how far from the spawner they can appear */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner", meta = (ClampMin = "0", Units = "cm"))
    float SpawnRadius = 300.f;

    /** once the door into a generation's room opens, it comes this much later */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations", meta = (ClampMin = "0", Units = "s"))
    float RoomOpenDelay = 1.5f;

    /** start generation 1 as soon as the game starts. turn off if something else calls Start Generations */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
    bool bSpawnOnStart = true;

    // ---- generations ----

    /** how many generations to beat. 1 = a single batch of flies */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations", meta = (ClampMin = "1"))
    int32 NumGenerations = 3;

    /** which flies each generation brings: the first entry is generation 1, and so on (past the end: the last entry).
     *  1 kitchen: 6 sniffers. easy to hit, they come right at you: learn to swing, quick first kills
     *  2 living room: 4 sniffers + 6 dodgers. the new trick: these see you swing. the sniffers keep the pressure on
     *  3 pantry: 3 sniffers + 3 dodgers, plus the boss. few enough that the boss is the fight
     *  empty = the old way (Count, Extra Flies Per Generation, Other Fly Share) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations")
    TArray<FFlyGenerationPlan> GenerationPlans;

    /** the sniffer for Generation Plans (and egg hatchlings). empty = Fly Class */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations")
    TSubclassOf<AFlyBase> SnifferClass;

    /** the dodger for Generation Plans. empty = Other Fly Class, or Fly Class */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations")
    TSubclassOf<AFlyBase> DodgerClass;

    /** each generation brings this many more flies than the one before (only used when Generation Plans is empty) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations", meta = (ClampMin = "0"))
    int32 ExtraFliesPerGeneration = 3;

    /** break between a generation dying and the next one arriving */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Generations", meta = (ClampMin = "0", Units = "s"))
    float TimeBetweenGenerations = 4.f;

    // ---- boss ----

    /** the final boss (BP_BossFly). empty = no boss */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Boss")
    TSubclassOf<AFlyBase> BossFlyClass;

    /** the generation the boss comes with (it joins that generation's flies). past the last one = the last one */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Boss", meta = (ClampMin = "1"))
    int32 BossGeneration = 3;

    // ---- eggs ----

    /** when the swarm's hunger drops to this, it's full and lays eggs in the banana (0 to 1) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Eggs", meta = (ClampMin = "0", ClampMax = "1"))
    float FullHunger = 0.5f;

    /** extra flies (sniffers: hungry hatchlings) the next generation gets when this one laid eggs */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Eggs", meta = (ClampMin = "0"))
    int32 FliesFromEggs = 4;

    // ---- lost flies ----

    /** a fly that hasn't moved for this long is stuck (e.g. spawned inside furniture) and gets put back near the spawner */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Lost Flies", meta = (ClampMin = "1", Units = "s"))
    float StuckSeconds = 8.f;

    /** a fly farther than Lost Distance from the banana for Lost Seconds is lost (e.g. out of the room) and gets put back */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Lost Flies", meta = (ClampMin = "100", Units = "cm"))
    float LostDistance = 1500.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Lost Flies", meta = (ClampMin = "1", Units = "s"))
    float LostSeconds = 8.f;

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

    /** the boss arrived */
    UFUNCTION(BlueprintImplementableEvent, Category = "Spawner", meta = (DisplayName = "On Boss Arrived"))
    void BP_OnBossArrived(AFlyBase* NewBoss);

public:
    AFlySpawner();

    /** same as the Blueprint events above, for C++ (the HUD's center messages listen to these) */
    FFlyGenerationStartedEvent OnGenerationStarted;
    FFlyEggsLaidEvent OnEggsLaid;
    FFlyGenerationsClearedEvent OnAllGenerationsCleared;
    FFlyBossArrivedEvent OnBossArrived;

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

    /** how many flies the current generation started with */
    int32 GetGenerationSize() const { return GenerationSize; }

    /** how many of the current generation are dead */
    int32 GetKilledThisGeneration() const { return FMath::Max(GenerationSize - AliveFlies.Num(), 0); }

    /** sends the boss now (Boss Fly Class), as part of the current generation. for testing: console command Fly.SpawnBoss */
    UFUNCTION(BlueprintCallable, Category = "Spawner|Boss")
    AFlyBase* SpawnBossNow();

    /** the boss, if it's out (alive or dead), else null */
    AFlyBase* GetBoss() const { return Boss.Get(); }

    /** extra flies (from the banana cross) join the current generation: it isn't over until they're dead too.
     *  if the generation had just died, the break before the next one is called off until they are.
     *  after the last generation (the player won) they're just extra, nobody counts them */
    void AdoptFlies(const TArray<AFlyBase*>& Flies);

    /** how many generations are all dead (1 = generation 1 is). the living room door opens after 1 */
    UFUNCTION(BlueprintPure, Category = "Spawner")
    int32 GetGenerationsCleared() const;

    /** how many generations there are in total */
    UFUNCTION(BlueprintPure, Category = "Spawner")
    int32 GetNumGenerations() const { return NumGenerations; }

    /** average hunger of the living flies: 1 = starving, 0 = stuffed. 1 when none are alive */
    UFUNCTION(BlueprintPure, Category = "Spawner")
    float GetSwarmHunger() const;
};
