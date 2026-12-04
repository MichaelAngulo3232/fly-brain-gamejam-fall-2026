// BossFly: the final boss. Its brain is boss.bin, the whole central brain of a real fruit fly (52,884 neurons,
// 1.4 million connections), running nonstop on its own thread:
//   - it smells the banana all the time (both antennae), and attacks when its chase neurons fire
//   - it dodges when its giant fiber fires, same as the dodger (this brain dodges from its right far better than from its left)
//   - every hit destroys the neurons where it was hit (left / right, top / bottom of its head), so the damage changes
//     what it can still do. the HUD brain picture shows every neuron firing, and the damage drawn like a lesion in a
//     neuroscience figure (dead neurons cut out, hatched, with the torn edge outlined)
// Bigger, 3x the health, twice the bite of a normal fly.
// Make a Blueprint of it with tools/make_boss_fly.py (copies BP_DodgerFly, so it keeps the fly model).

#pragma once

#include "CoreMinimal.h"
#include "DodgerFly.h"
#include "BossFly.generated.h"

UCLASS(Abstract, Blueprintable)
class FRUIT_FLY_GAME_API ABossFly : public ADodgerFly
{
    GENERATED_BODY()

private:
    /** top speed before any brain damage */
    float HealthySpeed = 0.f;

    /** chase neuron spikes already looked at */
    int64 ChaseCounted = 0;

    /** chase spikes in the current burst, and when the last one came */
    int32 RecentChase = 0;
    double LastChaseTime = -1000.0;

    /** time before its brain can start another attack */
    float AttackCooldownLeft = 0.f;

    /** BRAIN DAMAGE! shows for this long after a hit */
    float BrainDamageWordLeft = 0.f;

    /** the banana's smell at each antenna -> the brain's smell neurons */
    void FeedSmell();

    /** chase neurons fired enough -> attack */
    void CheckChase(float DeltaTime);

    /** the hit destroys neurons where it landed on the head */
    void DamageBrainAt(const FVector& HitLocation, float Damage);

protected:
    virtual void BeginPlay() override;

    // ---- body ----

    /** how much bigger than a normal fly (its hitbox and bite reach grow with it) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "1", ClampMax = "6"))
    float BodyScale = 2.5f;

    /** top speed compared to its Blueprint's (1.25 = 25% faster) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "0.5", ClampMax = "3"))
    float SpeedBoost = 1.25f;

    /** eye color (the EyeColor setting of M_FlyEyes), so you can tell it's the boss */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss")
    FLinearColor BossEyeColor = FLinearColor(1.f, 0.04f, 0.3f);

    // ---- smell -> attack ----

    /** it smells the banana from this far away. closer = stronger */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "100", Units = "cm"))
    float SmellRange = 1500.f;

    /** smell strength (1 = normal). the closer and hungrier it is, the more often its chase neurons fire
     *  (measured numbers next to BossFullSmellHz in BossFly.cpp). higher = more attacks */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "0", ClampMax = "3"))
    float SmellStrength = 1.f;

    /** chase neuron spikes in one burst that start an attack (a full burst is about 20 to 30) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "1"))
    int32 ChaseSpikesToAttack = 3;

    /** how long one attack (a dive at the banana) lasts */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "0.1", Units = "s"))
    float AttackTime = 2.5f;

    /** rest after an attack before the chase neurons can start another */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "0", Units = "s"))
    float AttackCooldown = 1.f;

    // ---- brain damage ----

    /** size of the hole one hit (1 damage) makes in its brain, in micrometers (the brain is about 800 wide).
     *  measured: 38 leaves about half the brain alive after 30 hits */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "0", ClampMax = "200"))
    float BrainDamageRadius = 38.f;

    /** game rule: how hard it veers when one side of its brain is more damaged than the other (it turns toward the
     *  damaged side, like a fly with one side's motor drive gone) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "0", ClampMax = "10"))
    float LopsidedTurn = 3.f;

    /** game rule: its speed with every movement (descending) neuron dead, compared to healthy. it slows down as they die */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Boss", meta = (ClampMin = "0", ClampMax = "1"))
    float SlowestSpeed = 0.45f;

    virtual float GetTurnBias() const override;

public:
    ABossFly();

    virtual void Tick(float DeltaTime) override;

    /** every hit also damages its brain */
    virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
        AController* EventInstigator, AActor* DamageCauser) override;

    /** dead: its brain's thread stops */
    virtual void HandleDeath() override;

    virtual FString GetKindName() const override { return TEXT("BOSS"); }

    virtual bool IsBoss() const override { return true; }

    /** BRAIN DAMAGE! right after a hit, SPLAT once it's dead */
    virtual FString GetGameWord() const override;
};
