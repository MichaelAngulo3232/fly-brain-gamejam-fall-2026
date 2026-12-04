// HouseBouncePad.cpp

#include "HouseBouncePad.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    // the squash spring: stiffness and damping (springs back in about a third of a second, with one little wobble)
    constexpr float PadSpringStiffness = 260.f;
    constexpr float PadSpringDamping = 14.f;

    // a landing this fast squashes the cushions all the way to Max Squash
    constexpr float PadFullSquashSpeed = 1800.f;
}

AHouseBouncePad::AHouseBouncePad()
{
    PrimaryActorTick.bCanEverTick = true;   // watches for the banana landing on it

    Cushion = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cushion"));
    Cushion->SetMobility(EComponentMobility::Movable);
    Cushion->SetCollisionProfileName(TEXT("BlockAll"));
    RootComponent = Cushion;
}

void AHouseBouncePad::BeginPlay()
{
    Super::BeginPlay();
    PlacedScale = Cushion->GetRelativeScale3D();
}

void AHouseBouncePad::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
    UCharacterMovementComponent* PlayerMove = Player ? Player->GetCharacterMovement() : nullptr;
    if (PlayerMove)
    {
        const bool bFalling = PlayerMove->IsFalling();

        // it just landed: on the cushions, and hard enough? throw it back up
        if (!bFalling && bWasFalling && PlayerMove->IsMovingOnGround()
            && PlayerMove->CurrentFloor.HitResult.GetComponent() == Cushion.Get() && LastFallSpeed >= MinLandingSpeed)
        {
            const float Bounce = FMath::Clamp(LastFallSpeed * Springiness, MinBounce, MaxBounce);
            Player->LaunchCharacter(FVector(0.f, 0.f, Bounce), false, true);
            Squash = MaxSquash * FMath::Clamp(LastFallSpeed / PadFullSquashSpeed, 0.35f, 1.f);
            SquashSpeed = 0.f;
            BP_OnBounce(Bounce);
        }

        if (bFalling)
        {
            LastFallSpeed = FMath::Max(static_cast<float>(-PlayerMove->Velocity.Z), 0.f);
        }
        bWasFalling = bFalling;
    }

    // the cushions spring back (pivot at the bottom, so they squash down onto the couch)
    if (Squash != 0.f || SquashSpeed != 0.f)
    {
        SquashSpeed += (-PadSpringStiffness * Squash - PadSpringDamping * SquashSpeed) * DeltaTime;
        Squash += SquashSpeed * DeltaTime;
        if (FMath::Abs(Squash) < 0.002f && FMath::Abs(SquashSpeed) < 0.02f)
        {
            Squash = 0.f;
            SquashSpeed = 0.f;
        }
        const float Spread = 1.f + Squash * 0.12f;   // squashed things bulge out a little
        Cushion->SetRelativeScale3D(PlacedScale * FVector(Spread, Spread, 1.f - Squash));
    }
}
