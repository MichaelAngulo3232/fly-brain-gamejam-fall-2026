// ScriptedFly: a fly flown by simple code, no brain. make a child blueprint for the look, spawn as many as you want.

#pragma once

#include "CoreMinimal.h"
#include "FlyBase.h"
#include "ScriptedFly.generated.h"

/** what the scripted pilot is doing right now */
enum class EScriptedFlyMode : uint8
{
    Buzz,   // flying to random spots around the banana
    Dive,   // flying straight at the banana
    Flee    // dodged a swing, hiding for a bit
};

/** fly with a scripted pilot: buzzes around the banana, dives at it, dodges swings, comes back */
UCLASS(Abstract, Blueprintable)
class FRUIT_FLY_GAME_API AScriptedFly : public AFlyBase
{
    GENERATED_BODY()

private:
    EScriptedFlyMode Mode = EScriptedFlyMode::Buzz;
    FVector Waypoint = FVector::ZeroVector;   // where it's heading
    float TimeUntilNewWaypoint = 0.f;         // 0 at start, so it picks one right away
    float FleeTimeLeft = 0.f;

    /** the player, found at runtime */
    TWeakObjectPtr<APawn> Banana;

    /** decides where to go this frame, then steers there */
    void ScriptedPilot(float DeltaTime);

    /** picks the next spot: usually near the banana, sometimes the banana itself (unless bAllowDive is false) */
    void PickWaypoint(bool bAllowDive = true);

    /** turns the target into Apply Move values */
    void SteerToward(const FVector& Target);

protected:
    virtual void BeginPlay() override;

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

    // ---- dodging ----

    /** chance it dodges a swing (0 to 1) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Pilot", meta = (ClampMin = "0", ClampMax = "1"))
    float DodgeChance = 0.7f;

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
    virtual void Tick(float DeltaTime) override;

    virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override;
};
