// HouseHangingBulb.cpp

#include "HouseHangingBulb.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

namespace
{
    /** gravity, cm/s/s (the pendulum's speed comes from it and the cord length) */
    constexpr float BulbGravity = 980.f;

    /** a new bump counts at most this often (a fly pushing on it doesn't wind it up forever) */
    constexpr double BulbKickEvery = 0.25;
}

AHouseHangingBulb::AHouseHangingBulb()
{
    PrimaryActorTick.bCanEverTick = true;   // swings

    Mount = CreateDefaultSubobject<USceneComponent>(TEXT("Mount"));
    Mount->SetMobility(EComponentMobility::Movable);
    RootComponent = Mount;

    Swing = CreateDefaultSubobject<USceneComponent>(TEXT("Swing"));
    Swing->SetupAttachment(Mount);
    Swing->SetMobility(EComponentMobility::Movable);

    Cord = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cord"));
    Cord->SetupAttachment(Swing);
    Cord->SetMobility(EComponentMobility::Movable);
    Cord->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Cord->SetCastShadow(false);

    Bulb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bulb"));
    Bulb->SetupAttachment(Swing);
    Bulb->SetMobility(EComponentMobility::Movable);
    Bulb->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Bulb->SetCastShadow(false);   // the light is inside it

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
    Light->SetupAttachment(Swing);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetIntensity(1800.f);
    Light->SetAttenuationRadius(3800.f);
    Light->SetSourceRadius(15.f);
    Light->SetUseTemperature(true);
    Light->SetTemperature(3600.f);   // a plain bare bulb
    Light->SetCastShadows(true);     // the pantry's one shadow light: the swinging shadows are the point
}

void AHouseHangingBulb::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Cord->SetRelativeScale3D(FVector(1.0, 1.0, CordLength / 100.0));
    Bulb->SetRelativeLocation(FVector(0.0, 0.0, -CordLength));
    Light->SetRelativeLocation(FVector(0.0, 0.0, -CordLength - LightDrop));
}

void AHouseHangingBulb::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (Angle.IsNearlyZero(0.01) && AngleSpeed.IsNearlyZero(0.01))
    {
        return;   // hanging still
    }

    // a pendulum on each axis: gravity pulls it back to hanging straight down, damping calms it
    const float Pull = BulbGravity / FMath::Max(CordLength, 10.f);
    for (int32 Axis = 0; Axis < 2; ++Axis)
    {
        double& A = Axis == 0 ? Angle.X : Angle.Y;
        double& Speed = Axis == 0 ? AngleSpeed.X : AngleSpeed.Y;
        const double Accel = -Pull * FMath::Sin(FMath::DegreesToRadians(A)) * (180.0 / UE_DOUBLE_PI) - Damping * Speed;
        Speed += Accel * DeltaTime;
        A = FMath::Clamp(A + Speed * DeltaTime, -static_cast<double>(MaxAngle), static_cast<double>(MaxAngle));
    }
    if (Angle.IsNearlyZero(0.01) && AngleSpeed.IsNearlyZero(0.01))
    {
        Angle = FVector2D::ZeroVector;
        AngleSpeed = FVector2D::ZeroVector;
    }
    Swing->SetRelativeRotation(FRotator(Angle.X, 0.0, Angle.Y));
}

void AHouseHangingBulb::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
    bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
    Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

    if (!Other)
    {
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastKickTime < BulbKickEvery)
    {
        return;
    }
    LastKickTime = Now;
    Kick(Bulb->GetComponentLocation() - Other->GetActorLocation());   // away from whatever hit it
}

void AHouseHangingBulb::Kick(FVector Direction)
{
    const FVector Local = GetActorTransform().InverseTransformVectorNoScale(Direction).GetSafeNormal2D();
    if (Local.IsNearlyZero())
    {
        return;
    }
    // which way a little pitch and a little roll move the bulb, so the push goes the right way
    const FVector PitchMoves = FRotator(1.0, 0.0, 0.0).RotateVector(FVector(0.0, 0.0, -1.0)).GetSafeNormal2D();
    const FVector RollMoves = FRotator(0.0, 0.0, 1.0).RotateVector(FVector(0.0, 0.0, -1.0)).GetSafeNormal2D();
    AngleSpeed.X += KickSpeed * FVector::DotProduct(Local, PitchMoves);
    AngleSpeed.Y += KickSpeed * FVector::DotProduct(Local, RollMoves);
}
