// DodgerFly.cpp
// pilot copied from ScriptedFly.cpp; keep in sync manually

#include "DodgerFly.h"
#include "Engine/DamageEvents.h"
#include "FlyBrainComponent.h"
#include "FlyHouseSubsystem.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Kismet/GameplayStatics.h"
#include "fruit_fly_game.h"

namespace
{
    /** looming input (spikes per second into each looming neuron) for a swing at point blank with Loom Strength 1.
        measured on dodger.bin (poke 100 ms, decide within 250 ms): 1 Hz dodges 3%, 1.5 Hz 22%, 2 Hz 70%, 2.5 Hz 93%.
        so with the defaults: ~90% dodged right next to the fly, ~70% at 1 m, ~20% at 2 m, almost none past 3 m.
        lower Loom Strength (in the fly's Blueprint) = easier to hit */
    constexpr float DodgerFullLoomHz = 2.5f;

    /** brain picture: looming spikes per second that light the danger picture fully (a close swing makes ~400) */
    constexpr float DodgerLoomSpikesForFullGlow = 400.f;

    /** brain picture: smell neuron spikes per second that light the smell picture fully (a strong sniff makes ~300) */
    constexpr float DodgerSmellSpikesForFullGlow = 300.f;

    /** brain picture: how long a lit-up picture takes to fade out */
    constexpr float DodgerGlowFadeSeconds = 0.6f;

    /** brain picture: how long the red hit flash (and HIT!) lasts */
    constexpr float DodgerHitFlashSeconds = 0.5f;
}

ADodgerFly::ADodgerFly()
{
    Brain = CreateDefaultSubobject<UFlyBrainComponent>(TEXT("Brain"));
}

void ADodgerFly::BeginPlay()
{
    Super::BeginPlay();

    // every fly a little faster or slower, so the swarm doesn't move in lockstep
    if (UFloatingPawnMovement* Move = FindComponentByClass<UFloatingPawnMovement>())
    {
        Move->MaxSpeed *= FMath::FRandRange(1.f - SpeedVariation, 1.f + SpeedVariation);
    }

    Brain->LoadBrain(BrainFileName);   // logs a warning if it can't; NotifyDanger then uses the coin flip
}

void ADodgerFly::Tick(float DeltaTime)
{
    if (!IsDead())
    {
        // waiting on the brain: dodge the moment the giant fiber (the escape neuron) fires
        if (bAwaitingBrain)
        {
            PendingTimeLeft -= DeltaTime;
            const int32 Spikes = Brain->GetGiantFiberSpikes(EFlyBrainSide::Left) + Brain->GetGiantFiberSpikes(EFlyBrainSide::Right);
            if (Spikes > 0)
            {
                bAwaitingBrain = false;
                Brain->Stop();
                MoveGlow = 1.f;
                bMoveFromChase = false;
                UE_LOG(Logfruit_fly_game, Log, TEXT("%s: giant fiber fired (%d spikes) -> DODGE"), *GetName(), Spikes);
                StartDodge(PendingDanger);
            }
            else if (PendingTimeLeft <= 0.f || !Brain->IsRunning())
            {
                bAwaitingBrain = false;
                Brain->Stop();
                TooSlowTimeLeft = 1.f;
                UE_LOG(Logfruit_fly_game, Log, TEXT("%s: giant fiber stayed quiet -> no dodge"), *GetName());
            }
        }

        DodgerPilot(DeltaTime);   // decide first, so FlyBase moves on this frame's choice
    }
    UpdateBrainGlow(DeltaTime);   // dead flies too, so their picture fades out
    Super::Tick(DeltaTime);
}

float ADodgerFly::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
    if (Damage > 0.f)
    {
        HitFlash = 1.f;
    }
    return Damage;
}

void ADodgerFly::HandleDeath()
{
    const bool bWasAlive = !IsDead();
    Super::HandleDeath();
    if (bWasAlive)
    {
        DeathTime = GetWorld()->GetTimeSeconds();
        HitFlash = 1.f;
        bAwaitingBrain = false;
        Brain->Stop();
    }
}

void ADodgerFly::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
    Super::NotifyDanger(DangerLocation, DangerSource);   // keeps the On Danger blueprint event working

    if (IsDead())
    {
        return;
    }

    // no brain file: behave like the scripted fly
    if (!Brain->IsLoaded())
    {
        if (bFallbackToCoinFlip && FMath::FRand() <= FallbackDodgeChance)
        {
            StartDodge(DangerLocation);
        }
        return;
    }

    // already deciding about a swing: aim the dodge at the newest one
    if (bAwaitingBrain)
    {
        PendingDanger = DangerLocation;
        return;
    }

    // which side the swing comes from, relative to where the fly is facing
    const FVector ToDanger = DangerLocation - GetActorLocation();
    const bool bFromLeft = FVector::DotProduct(ToDanger, GetActorRightVector()) < 0.0;

    // closer swing = bigger looming shape = stronger input
    const float Closeness = 1.f - FMath::Clamp(static_cast<float>(ToDanger.Size()) / LoomMaxDistance, 0.f, 1.f);
    const float RateHz = DodgerFullLoomHz * LoomStrength * Closeness;
    if (RateHz <= 0.f)
    {
        return;   // too far to see
    }

    UE_LOG(Logfruit_fly_game, Log, TEXT("%s: swing from the %s at %.0f cm -> looming %.2f Hz"),
        *GetName(), bFromLeft ? TEXT("left") : TEXT("right"), ToDanger.Size(), RateHz);

    PendingDanger = DangerLocation;
    PendingTimeLeft = DecisionWindow;
    bAwaitingBrain = true;
    LastSwingTime = GetWorld()->GetTimeSeconds();
    LoomSpikesCounted = 0;   // the brain starts fresh, so its spike count does too
    Brain->StartLooming(bFromLeft ? EFlyBrainSide::Left : EFlyBrainSide::Right, RateHz, LoomPokeTime * 1000.f, DecisionWindow * 1000.f);
}

void ADodgerFly::UpdateBrainGlow(float DeltaTime)
{
    const float Fade = DeltaTime / DodgerGlowFadeSeconds;

    // spike counts start over at every new poke, so a smaller count than last frame means "new poke, count from 0"
    const int32 LoomSpikes = Brain->GetLoomSpikes();
    const int32 SmellSpikes = Brain->GetSmellSpikes();
    if (LoomSpikes < LoomSpikesCounted)
    {
        LoomSpikesCounted = 0;
    }
    if (SmellSpikes < SmellSpikesCounted)
    {
        SmellSpikesCounted = 0;
    }

    // danger / smell: spikes since last frame, as spikes per second. lights up fast, fades slowly
    if (DeltaTime > 0.f)
    {
        const float LitDanger = FMath::Min((LoomSpikes - LoomSpikesCounted) / DeltaTime / DodgerLoomSpikesForFullGlow, 1.f);
        const float LitSmell = FMath::Min((SmellSpikes - SmellSpikesCounted) / DeltaTime / DodgerSmellSpikesForFullGlow, 1.f);
        DangerGlow = FMath::Max(DangerGlow - Fade, LitDanger);
        SmellGlow = FMath::Max(SmellGlow - Fade, LitSmell);
    }
    LoomSpikesCounted = LoomSpikes;
    SmellSpikesCounted = SmellSpikes;

    // move: set to 1 when the giant fiber (Tick) or the chase neurons (ShowChase) fire, fades from there
    MoveGlow = FMath::Max(MoveGlow - Fade, 0.f);

    TooSlowTimeLeft = FMath::Max(TooSlowTimeLeft - DeltaTime, 0.f);
    HitFlash = FMath::Max(HitFlash - DeltaTime / DodgerHitFlashSeconds, 0.f);
}

FString ADodgerFly::GetBrainWord() const
{
    if (IsDead())
    {
        return FString();
    }
    if (MoveGlow > 0.f)
    {
        return bMoveFromChase ? TEXT("CHASE!") : TEXT("ESCAPE!");   // the chase neurons / the giant fiber fired
    }
    if (DangerGlow > 0.15f)
    {
        return TEXT("DANGER!");     // the looming detectors are firing
    }
    if (TooSlowTimeLeft > 0.f)
    {
        return TEXT("TOO SLOW");    // it saw the swing but the giant fiber stayed quiet
    }
    if (SmellGlow > 0.15f)
    {
        return TEXT("SMELLS YOU");  // the smell neurons are firing
    }
    return TEXT("CALM");            // nothing firing
}

int32 ADodgerFly::GetNeuronCount() const
{
    return Brain ? Brain->GetNeuronCount() : 0;
}

int32 ADodgerFly::GetAliveNeuronCount() const
{
    return Brain ? Brain->GetAliveNeuronCount() : 0;
}

UTexture2D* ADodgerFly::GetLiveBrainPicture() const
{
    return Brain ? Brain->GetLivePicture() : nullptr;
}

FString ADodgerFly::GetGameWord() const
{
    if (IsDead())
    {
        return TEXT("SPLAT");
    }
    if (HitFlash > 0.f)
    {
        return TEXT("HIT!");
    }
    return FString();
}

void ADodgerFly::StartDodge(const FVector& DangerLocation)
{
    // jump away from the swing, and a bit up
    FVector Away = GetActorLocation() - DangerLocation;
    Away.Z = 0.f;
    Away = Away.GetSafeNormal() + FVector(0.f, 0.f, 0.5f);
    Escape(Away);

    // hide out a ways, then come back
    Mode = EDodgerFlyMode::Flee;
    FleeTimeLeft = FMath::FRandRange(FleeMinTime, FleeMaxTime);
    Waypoint = GetActorLocation() + Away.GetSafeNormal() * FleeDistance;
}

void ADodgerFly::StartDive(float Seconds)
{
    if (!Banana.IsValid())
    {
        return;
    }
    Mode = EDodgerFlyMode::Dive;
    Waypoint = GetChaseSpot();
    TimeUntilNewWaypoint = Seconds;
}

void ADodgerFly::ShowChase()
{
    MoveGlow = 1.f;
    bMoveFromChase = true;
}

// ---- pilot: same as ScriptedFly ----

void ADodgerFly::DodgerPilot(float DeltaTime)
{
    // find the banana (it can spawn after the fly)
    if (!Banana.IsValid())
    {
        Banana = UGameplayStatics::GetPlayerPawn(this, 0);
        if (!Banana.IsValid())
        {
            ApplyMove(0.f, 0.f, 0.f);   // nothing to chase, hover
            return;
        }
    }

    if (Mode == EDodgerFlyMode::Flee)
    {
        // hide until the timer runs out, then come back
        FleeTimeLeft -= DeltaTime;
        if (FleeTimeLeft <= 0.f)
        {
            PickWaypoint();
        }
    }
    else
    {
        // a dive follows the banana as it moves, and bites when it gets there
        if (Mode == EDodgerFlyMode::Dive)
        {
            Waypoint = GetChaseSpot();
            if (TryBite(Banana.Get()))
            {
                PickWaypoint(false);   // got a bite in: back off and buzz around again
                SteerToward(RouteToward(Waypoint));
                return;
            }
        }

        // new spot when time's up or when it got there
        TimeUntilNewWaypoint -= DeltaTime;
        const bool bReached = FVector::DistSquared(GetActorLocation(), Waypoint) < FMath::Square(ReachDistance);
        if (TimeUntilNewWaypoint <= 0.f || bReached)
        {
            PickWaypoint();
        }
    }

    SteerToward(RouteToward(Waypoint));   // through the doorway first when the banana is in the other room
}

void ADodgerFly::PickWaypoint(bool bAllowDive)
{
    const FVector BananaLocation = GetChaseSpot();

    // starving flies dive as often as Dive Chance says, full ones hardly ever
    if (bAllowDive && FMath::FRand() < DiveChance * GetHunger())
    {
        // go straight for the banana
        Mode = EDodgerFlyMode::Dive;
        Waypoint = BananaLocation;
    }
    else
    {
        // random spot on a ring around the banana, at a random height
        Mode = EDodgerFlyMode::Buzz;
        const float Angle = FMath::FRandRange(0.f, 360.f);
        const float Radius = FMath::FRandRange(BuzzMinRadius, BuzzMaxRadius);
        const float Height = FMath::FRandRange(BuzzMinHeight, BuzzMaxHeight);
        Waypoint = BananaLocation + FRotator(0.f, Angle, 0.f).Vector() * Radius + FVector(0.f, 0.f, Height);
    }

    TimeUntilNewWaypoint = FMath::FRandRange(WaypointMinTime, WaypointMaxTime);
}

void ADodgerFly::SteerToward(const FVector& Target)
{
    const FVector ToTarget = Target - GetActorLocation();

    // turn: how far left or right the target is. FlyBase: turn 1 = left = yaw going down
    const double DesiredYaw = ToTarget.Rotation().Yaw;
    const float YawError = static_cast<float>(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, DesiredYaw));
    const float Turn = FMath::Clamp(-YawError / FullTurnAngle + GetTurnBias(), -1.f, 1.f);

    // forward: slow down when the target is behind, so it turns tight instead of looping wide
    const FVector FlatToTarget = FVector(ToTarget.X, ToTarget.Y, 0.f).GetSafeNormal();
    const float Facing = static_cast<float>(FVector::DotProduct(GetActorForwardVector(), FlatToTarget));   // 1 ahead, -1 behind
    const float Forward = FMath::Clamp(Facing, 0.2f, 1.f);

    // climb: up or down toward the target's height
    const float Climb = FMath::Clamp(static_cast<float>(ToTarget.Z) / FullClimbHeight, -1.f, 1.f);

    ApplyMove(Turn, Forward, Climb);
}

FVector ADodgerFly::GetChaseSpot() const
{
    if (!Banana.IsValid())
    {
        return GetActorLocation();
    }
    const UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this);
    return House ? House->GetChaseSpot(GetActorLocation(), Banana->GetActorLocation()) : Banana->GetActorLocation();
}

FVector ADodgerFly::RouteToward(const FVector& Target) const
{
    const UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this);
    return House ? House->GetRouteStep(GetActorLocation(), Target) : Target;
}
