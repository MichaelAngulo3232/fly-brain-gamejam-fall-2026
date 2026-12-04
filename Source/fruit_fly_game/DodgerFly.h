// DodgerFly: a fly that dodges swings using a real fruit fly brain (dodger.bin).
// Inherits straight from FlyBase so ScriptedFly stays untouched.
// The pilot (buzz / dive / flee) is copied from ScriptedFly; keep in sync manually.

#pragma once

#include "CoreMinimal.h"
#include "FlyBase.h"
#include "DodgerFly.generated.h"

class UFlyBrainComponent;

/** what the pilot is doing right now (own copy, so we never include ScriptedFly.h) */
enum class EDodgerFlyMode : uint8
{
    Buzz,   // flying to random spots around the banana
    Dive,   // flying straight at the banana
    Flee    // dodged a swing, hiding for a bit
};

/** fly that buzzes around the banana, dives at it, and asks a real brain whether to dodge a swing */
UCLASS(Abstract, Blueprintable)
class FRUIT_FLY_GAME_API ADodgerFly : public AFlyBase
{
    GENERATED_BODY()

private:
    // ---- pilot state ----

    EDodgerFlyMode Mode = EDodgerFlyMode::Buzz;
    FVector Waypoint = FVector::ZeroVector;   // where it's heading
    float TimeUntilNewWaypoint = 0.f;         // 0 at start, so it picks one right away
    float FleeTimeLeft = 0.f;

    /** the player, found at runtime */
    TWeakObjectPtr<APawn> Banana;

    // ---- brain state ----

    /** true while the brain is still deciding on a swing */
    bool bAwaitingBrain = false;
    FVector PendingDanger = FVector::ZeroVector;
    float PendingTimeLeft = 0.f;

    // ---- pilot ----

    /** decides where to go this frame, then steers there */
    void DodgerPilot(float DeltaTime);

    /** picks the next spot: usually near the banana, sometimes the banana itself (unless bAllowDive is false) */
    void PickWaypoint(bool bAllowDive = true);

    /** turns the target into Apply Move values */
    void SteerToward(const FVector& Target);

    /** jump away from the danger and go hide (the part ScriptedFly does after its coin flip) */
    void StartDodge(const FVector& DangerLocation);

protected:
    virtual void BeginPlay() override;

    // ---- brain ----

    /** this fly's neurons. runs dodger.bin off the game thread */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fly|Brain")
    TObjectPtr<UFlyBrainComponent> Brain;

    /** brain file inside Content/Brains */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Brain")
    FString BrainFileName = TEXT("dodger.bin");

    /** looming poke strength at point blank (0 to 1). the main tuning knob */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Brain", meta = (ClampMin = "0", ClampMax = "1"))
    float LoomStrength = 1.f;

    /** swings farther than this give no poke. closer = stronger */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Brain", meta = (ClampMin = "1", Units = "cm"))
    float LoomMaxDistance = 500.f;

    /** how long the looming input is held */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Brain", meta = (ClampMin = "0.01", Units = "s"))
    float LoomPokeTime = 0.1f;

    /** how long to wait for the giant fiber before deciding "didn't dodge" */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Brain", meta = (ClampMin = "0.01", Units = "s"))
    float DecisionWindow = 0.25f;

    /** if the brain file fails to load, use a coin flip instead */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Brain")
    bool bFallbackToCoinFlip = true;

    /** chance it dodges when the brain isn't available (0 to 1) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Brain", meta = (ClampMin = "0", ClampMax = "1"))
    float FallbackDodgeChance = 0.7f;

    // ---- buzzing ----

    /** closest it buzzes to the banana */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", Units = "cm"))
    float BuzzMinRadius = 150.f;

    /** farthest it buzzes from the banana */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", Units = "cm"))
    float BuzzMaxRadius = 400.f;

    /** lowest it buzzes, above the banana's middle */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (Units = "cm"))
    float BuzzMinHeight = 50.f;

    /** highest it buzzes, above the banana's middle */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (Units = "cm"))
    float BuzzMaxHeight = 250.f;

    /** shortest time before picking a new spot */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0.05", Units = "s"))
    float WaypointMinTime = 0.4f;

    /** longest time before picking a new spot */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0.05", Units = "s"))
    float WaypointMaxTime = 1.2f;

    /** this close counts as arrived */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "1", Units = "cm"))
    float ReachDistance = 80.f;

    /** chance each new spot is a dive at the banana (0 to 1) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", ClampMax = "1"))
    float DiveChance = 0.15f;

    // ---- fleeing ----

    /** how far away it hides after dodging */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", Units = "cm"))
    float FleeDistance = 700.f;

    /** shortest hide time before coming back */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", Units = "s"))
    float FleeMinTime = 1.f;

    /** longest hide time before coming back */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", Units = "s"))
    float FleeMaxTime = 2.5f;

    // ---- steering ----

    /** degrees off target that gives a full-strength turn. smaller = twitchier */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "1", ClampMax = "180", Units = "deg"))
    float FullTurnAngle = 30.f;

    /** height difference that gives a full-strength climb */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "1", Units = "cm"))
    float FullClimbHeight = 100.f;

    /** each fly's top speed is randomly this much faster or slower (0.15 = 15%) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", ClampMax = "0.9"))
    float SpeedVariation = 0.15f;

public:
    ADodgerFly();

    virtual void Tick(float DeltaTime) override;

    /** swing incoming: poke the brain's looming neurons instead of rolling a coin */
    virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override;
};