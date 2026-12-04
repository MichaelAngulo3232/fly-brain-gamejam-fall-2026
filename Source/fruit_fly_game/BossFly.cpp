// BossFly.cpp

#include "BossFly.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "FlyBrainComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "fruit_fly_game.h"

namespace
{
    /** smell input (spikes per second into each fruit smell neuron) with the banana right next to it, Smell Strength 1,
        average appetite. measured on boss.bin with steady smell: 0.1 Hz = an attack every ~5 s, 0.15 = every ~1.7 s,
        0.2 = every ~0.8 s. hungry bosses get up to x1.4, full ones x0.6 */
    constexpr float BossFullSmellHz = 0.18f;

    /** how much stronger the antenna nearer the banana smells it (0.3 = 30%) */
    constexpr float BossAntennaDifference = 0.3f;

    /** BRAIN DAMAGE! stays up this long after a hit */
    constexpr float BossBrainDamageWordSeconds = 1.f;
}

ABossFly::ABossFly()
{
    BrainFileName = TEXT("boss.bin");
    MaxHealth = 30.f;           // 3x a normal fly
    BiteDamage = 0.5f;          // 2x a normal fly
    RemoveAfterDeath = 8.f;     // the body stays a while
    DiveChance = 0.f;           // no dice: its chase neurons decide when it attacks
    LoomStrength = 0.8f;        // up close: dodges ~90% of swings from its right, ~25% from its left (measured)
}

void ABossFly::BeginPlay()
{
    Super::BeginPlay();   // the dodger part: speed variation, loads boss.bin

    SetActorScale3D(FVector(BodyScale));

    if (UFloatingPawnMovement* Move = FindComponentByClass<UFloatingPawnMovement>())
    {
        Move->MaxSpeed *= SpeedBoost;
        HealthySpeed = Move->MaxSpeed;
    }

    // its eyes: a color no other fly has
    if (UStaticMeshComponent* Mesh = FindComponentByClass<UStaticMeshComponent>())
    {
        for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
        {
            const UMaterialInterface* Material = Mesh->GetMaterial(Slot);
            if (Material && Material->GetName().Contains(TEXT("Eye")))
            {
                if (UMaterialInstanceDynamic* Eyes = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
                {
                    Eyes->SetVectorParameterValue(TEXT("EyeColor"), BossEyeColor);
                }
            }
        }
    }

    // the whole brain, running nonstop on its own thread
    if (!Brain->StartLiving())
    {
        UE_LOG(Logfruit_fly_game, Warning, TEXT("%s: brain isn't running, it will only dodge by coin flip"), *GetName());
    }
}

void ABossFly::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);   // the dodger part: swing decisions from its giant fiber, flying, brain picture glows

    BrainDamageWordLeft = FMath::Max(BrainDamageWordLeft - DeltaTime, 0.f);
    if (IsDead() || !Brain->IsLiving())
    {
        return;
    }

    FeedSmell();
    CheckChase(DeltaTime);

    // game rule: fewer movement neurons, slower flying
    if (UFloatingPawnMovement* Move = FindComponentByClass<UFloatingPawnMovement>())
    {
        Move->MaxSpeed = HealthySpeed * FMath::Lerp(SlowestSpeed, 1.f, Brain->GetLiveReport().AliveMovement);
    }
}

void ABossFly::FeedSmell()
{
    // (not named Banana: DodgerFly already has a Banana, and Windows won't build a local with the same name)
    const APawn* BananaPawn = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!BananaPawn)
    {
        Brain->SetSteadySense(EFlyBrainSense::Smell, 0.f, 0.f);
        return;
    }

    const FVector ToBanana = BananaPawn->GetActorLocation() - GetActorLocation();
    const float Closeness = 1.f - FMath::Clamp(static_cast<float>(ToBanana.Size()) / SmellRange, 0.f, 1.f);

    // hungrier = smells harder. the antenna on the banana's side gets a bit more
    const float RateHz = BossFullSmellHz * SmellStrength * Closeness * FMath::Lerp(0.6f, 1.4f, GetHunger());
    const float BananaOnRight = static_cast<float>(FVector::DotProduct(ToBanana.GetSafeNormal(), GetActorRightVector()));
    Brain->SetSteadySense(EFlyBrainSense::Smell,
        RateHz * (1.f - BossAntennaDifference * BananaOnRight),
        RateHz * (1.f + BossAntennaDifference * BananaOnRight));
}

void ABossFly::CheckChase(float DeltaTime)
{
    AttackCooldownLeft = FMath::Max(AttackCooldownLeft - DeltaTime, 0.f);

    // new chase spikes since last frame. a burst ends after 0.3 s without one
    const FFlyBrainLiveReport& Report = Brain->GetLiveReport();
    const int64 Chase = Report.ChaseSpikes[0] + Report.ChaseSpikes[1];
    const double Now = GetWorld()->GetTimeSeconds();
    if (Chase > ChaseCounted)
    {
        RecentChase += static_cast<int32>(Chase - ChaseCounted);
        ChaseCounted = Chase;
        LastChaseTime = Now;
    }
    else if (Now - LastChaseTime > 0.3)
    {
        RecentChase = 0;
    }

    if (RecentChase >= ChaseSpikesToAttack && AttackCooldownLeft <= 0.f && !IsDiving() && !IsFleeing() && !IsDecidingAboutSwing())
    {
        UE_LOG(Logfruit_fly_game, Log, TEXT("%s: chase neurons fired (%d spikes) -> ATTACK"), *GetName(), RecentChase);
        RecentChase = 0;
        AttackCooldownLeft = AttackTime + AttackCooldown;
        ShowChase();
        StartDive(AttackTime);
    }
}

float ABossFly::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
    if (Damage > 0.f && !IsDead())
    {
        FVector HitLocation = GetActorLocation();
        if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
        {
            HitLocation = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.ImpactPoint;
        }
        DamageBrainAt(HitLocation, Damage);
    }
    return Damage;
}

void ABossFly::DamageBrainAt(const FVector& HitLocation, float Damage)
{
    // where the hit landed, from the fly's point of view: -1 to 1 across its body (right = +), and up / down
    const USphereComponent* Hitbox = FindComponentByClass<USphereComponent>();
    const float Reach = Hitbox ? FMath::Max(Hitbox->GetUnscaledSphereRadius(), 1.f) : 20.f;
    const FVector Local = GetActorTransform().InverseTransformPosition(HitLocation) / Reach;

    // the same spot on its brain (front view: the brain's x runs from its left side to its right, y from top to bottom),
    // a bit spread so hits from the same direction don't all land in one hole. a hit with no spot lands anywhere
    const bool bHasSpot = !Local.IsNearlyZero(0.05);
    const float AcrossX = FMath::Clamp((bHasSpot ? static_cast<float>(Local.Y) : 0.f) + FMath::FRandRange(bHasSpot ? -0.35f : -0.9f, bHasSpot ? 0.35f : 0.9f), -1.f, 1.f);
    const float AcrossY = FMath::Clamp((bHasSpot ? -static_cast<float>(Local.Z) : 0.f) + FMath::FRandRange(bHasSpot ? -0.35f : -0.9f, bHasSpot ? 0.35f : 0.9f), -1.f, 1.f);
    const float Radius = BrainDamageRadius * FMath::Sqrt(Damage);
    Brain->DamageBrain(AcrossX, AcrossY, Radius);
    BrainDamageWordLeft = BossBrainDamageWordSeconds;

    UE_LOG(Logfruit_fly_game, Log, TEXT("%s: hit on its %s, %s -> brain damage (%.0f um hole), %d neurons were alive"),
        *GetName(), AcrossX < 0.f ? TEXT("left") : TEXT("right"), AcrossY < 0.f ? TEXT("top") : TEXT("bottom"),
        Radius, Brain->GetAliveNeuronCount());
}

float ABossFly::GetTurnBias() const
{
    // game rule: more neurons dead on one side -> it veers that way (turn 1 = left)
    if (!Brain || IsDead())
    {
        return 0.f;
    }
    const FFlyBrainLiveReport& Report = Brain->GetLiveReport();
    return FMath::Clamp((Report.AliveRight - Report.AliveLeft) * LopsidedTurn, -0.6f, 0.6f);
}

void ABossFly::HandleDeath()
{
    Super::HandleDeath();   // the dodger part: SPLAT, stops deciding
    Brain->StopLiving();
}

FString ABossFly::GetGameWord() const
{
    if (IsDead())
    {
        return TEXT("SPLAT");
    }
    if (BrainDamageWordLeft > 0.f)
    {
        return TEXT("BRAIN DAMAGE!");
    }
    return Super::GetGameWord();
}
