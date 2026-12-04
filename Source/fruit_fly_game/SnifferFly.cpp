// SnifferFly.cpp

#include "SnifferFly.h"
#include "FlyBrainComponent.h"
#include "Kismet/GameplayStatics.h"
#include "fruit_fly_game.h"

namespace
{
    /** smell input (spikes per second into each smell neuron) with the banana right next to it, Smell Strength 1
        and an average appetite. hungry flies get up to x1.5, stuffed ones x0.5 */
    constexpr float SnifferFullSmellHz = 0.8f;
}

ASnifferFly::ASnifferFly()
{
    BrainFileName = TEXT("sniffer.bin");
    DiveChance = 0.f;   // no dice roll: the brain's chase neurons decide when it attacks
}

void ASnifferFly::BeginPlay()
{
    Super::BeginPlay();
    TimeUntilSniff = FMath::FRandRange(0.f, SniffEveryMax);   // spread the swarm's sniffs out
}

void ASnifferFly::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);   // the dodger part: swing decisions, flying, brain picture

    if (IsDead() || !Brain->CanSense(EFlyBrainSense::Smell))
    {
        return;
    }

    // a swing took the brain over
    if (IsDecidingAboutSwing())
    {
        bSniffing = false;
        return;
    }

    if (bSniffing)
    {
        SniffTimeLeft -= DeltaTime;
        const int32 Chase = Brain->GetChaseSpikes(EFlyBrainSide::Left) + Brain->GetChaseSpikes(EFlyBrainSide::Right);
        if (Chase > 0)
        {
            bSniffing = false;
            Brain->Stop();
            UE_LOG(Logfruit_fly_game, Log, TEXT("%s: chase neurons fired (%d spikes) -> ATTACK"), *GetName(), Chase);
            ShowChase();
            StartDive(AttackTime);
        }
        else if (SniffTimeLeft <= 0.f || !Brain->IsRunning())
        {
            bSniffing = false;
            Brain->Stop();
        }
        return;
    }

    if (IsDiving())
    {
        return;   // already attacking
    }

    TimeUntilSniff -= DeltaTime;
    if (TimeUntilSniff <= 0.f)
    {
        TimeUntilSniff = FMath::FRandRange(SniffEveryMin, FMath::Max(SniffEveryMin, SniffEveryMax));
        StartSniff();
    }
}

void ASnifferFly::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
    bSniffing = false;
    Super::NotifyDanger(DangerLocation, DangerSource);
}

void ASnifferFly::StartSniff()
{
    const APawn* Banana_manual_fix = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!Banana_manual_fix)
    {
        return;
    }

    const float Distance = static_cast<float>(FVector::Dist(GetActorLocation(), Banana_manual_fix->GetActorLocation()));
    const float Closeness = 1.f - FMath::Clamp(Distance / SmellRange, 0.f, 1.f);
    if (Closeness <= 0.f)
    {
        return;   // too far to smell
    }

    // hungry flies smell harder: x0.5 when stuffed, x1.5 when starving
    const float RateHz = SnifferFullSmellHz * SmellStrength * Closeness * FMath::Lerp(0.5f, 1.5f, GetHunger());

    // both antennae the same: this brain's chase neurons don't care which side the smell comes from
    Brain->StartPoke(EFlyBrainSense::Smell, RateHz, RateHz, SniffTime * 1000.f, SniffWindow * 1000.f);
    bSniffing = true;
    SniffTimeLeft = SniffWindow;
    UE_LOG(Logfruit_fly_game, Verbose, TEXT("%s: sniff at %.0f cm -> smell %.2f Hz"), *GetName(), Distance, RateHz);
}
