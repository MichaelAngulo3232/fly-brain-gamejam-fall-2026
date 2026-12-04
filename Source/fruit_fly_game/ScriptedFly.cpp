// ScriptedFly.cpp

#include "ScriptedFly.h"
#include "FlyHouseSubsystem.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Kismet/GameplayStatics.h"


namespace
{
    /** where to go for the banana: the banana, or outside the fridge door when it's shut in there */
    FVector ScriptedChaseSpot(const AActor* Fly, const AActor* Target)
    {
        const UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(Fly);
        return House ? House->GetChaseSpot(Fly->GetActorLocation(), Target->GetActorLocation()) : Target->GetActorLocation();
    }

    /** the next point on the way to Goal: through the doorway when it's in the other room */
    FVector ScriptedRouteStep(const AActor* Fly, const FVector& Goal)
    {
        const UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(Fly);
        return House ? House->GetRouteStep(Fly->GetActorLocation(), Goal) : Goal;
    }
}

void AScriptedFly::BeginPlay()
{
    Super::BeginPlay();

    // every fly a little faster or slower, so the swarm doesn't move in lockstep
    if (UFloatingPawnMovement* Move = FindComponentByClass<UFloatingPawnMovement>())
    {
        Move->MaxSpeed *= FMath::FRandRange(1.f - SpeedVariation, 1.f + SpeedVariation);
    }
}

void AScriptedFly::Tick(float DeltaTime)
{
    if (!IsDead())
    {
        ScriptedPilot(DeltaTime);   // decide first, so FlyBase moves on this frame's choice
    }
    Super::Tick(DeltaTime);
}

void AScriptedFly::ScriptedPilot(float DeltaTime)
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

    if (Mode == EScriptedFlyMode::Flee)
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
        if (Mode == EScriptedFlyMode::Dive)
        {
            Waypoint = ScriptedChaseSpot(this, Banana.Get());
            if (TryBite(Banana.Get()))
            {
                PickWaypoint(false);   // got a bite in: back off and buzz around again
                SteerToward(ScriptedRouteStep(this, Waypoint));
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

    SteerToward(ScriptedRouteStep(this, Waypoint));   // through the doorway first when the banana is in the other room
}

void AScriptedFly::PickWaypoint(bool bAllowDive)
{
    const FVector BananaLocation = ScriptedChaseSpot(this, Banana.Get());

    // starving flies dive as often as Dive Chance says, full ones hardly ever
    if (bAllowDive && FMath::FRand() < DiveChance * GetHunger())
    {
        // go straight for the banana
        Mode = EScriptedFlyMode::Dive;
        Waypoint = BananaLocation;
    }
    else
    {
        // random spot on a ring around the banana, at a random height
        Mode = EScriptedFlyMode::Buzz;
        const float Angle = FMath::FRandRange(0.f, 360.f);
        const float Radius = FMath::FRandRange(BuzzMinRadius, BuzzMaxRadius);
        const float Height = FMath::FRandRange(BuzzMinHeight, BuzzMaxHeight);
        Waypoint = BananaLocation + FRotator(0.f, Angle, 0.f).Vector() * Radius + FVector(0.f, 0.f, Height);
    }

    TimeUntilNewWaypoint = FMath::FRandRange(WaypointMinTime, WaypointMaxTime);
}

void AScriptedFly::SteerToward(const FVector& Target)
{
    const FVector ToTarget = Target - GetActorLocation();

    // turn: how far left or right the target is. FlyBase: turn 1 = left = yaw going down
    const double DesiredYaw = ToTarget.Rotation().Yaw;
    const float YawError = static_cast<float>(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, DesiredYaw));
    const float Turn = FMath::Clamp(-YawError / FullTurnAngle, -1.f, 1.f);

    // forward: slow down when the target is behind, so it turns tight instead of looping wide
    const FVector FlatToTarget = FVector(ToTarget.X, ToTarget.Y, 0.f).GetSafeNormal();
    const float Facing = static_cast<float>(FVector::DotProduct(GetActorForwardVector(), FlatToTarget));   // 1 ahead, -1 behind
    const float Forward = FMath::Clamp(Facing, 0.2f, 1.f);

    // climb: up or down toward the target's height
    const float Climb = FMath::Clamp(static_cast<float>(ToTarget.Z) / FullClimbHeight, -1.f, 1.f);

    ApplyMove(Turn, Forward, Climb);
}

void AScriptedFly::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
    Super::NotifyDanger(DangerLocation, DangerSource);   // keeps the On Danger blueprint event working

    if (IsDead() || FMath::FRand() > DodgeChance)
    {
        return;   // too slow this time
    }

    // jump away from the swing, and a bit up
    FVector Away = GetActorLocation() - DangerLocation;
    Away.Z = 0.f;
    Away = Away.GetSafeNormal() + FVector(0.f, 0.f, 0.5f);
    Escape(Away);

    // hide out a ways, then come back
    Mode = EScriptedFlyMode::Flee;
    FleeTimeLeft = FMath::FRandRange(FleeMinTime, FleeMaxTime);
    Waypoint = GetActorLocation() + Away.GetSafeNormal() * FleeDistance;
}
