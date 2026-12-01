// FlyBase.cpp

#include "FlyBase.h"
#include "AIController.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "DrawDebugHelpers.h"

AFlyBase::AFlyBase()
{
    PrimaryActorTick.bCanEverTick = true;   // lets Tick run

    // hitbox is the root, so it moves the whole fly
    Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    Collision->InitSphereRadius(20.f);
    Collision->SetCollisionProfileName(TEXT("Pawn"));
    Collision->SetMobility(EComponentMobility::Movable);
    RootComponent = Collision;

    // mesh is just for looks
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(Collision);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetMobility(EComponentMobility::Movable);

    Movement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("Movement"));
    Movement->UpdatedComponent = Collision;
    Movement->MaxSpeed = 600.f;

    // flying movement needs a controller
    AIControllerClass = AAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    // we turn the fly ourselves
    bUseControllerRotationYaw = false;
    bUseControllerRotationPitch = false;
    bUseControllerRotationRoll = false;
}

void AFlyBase::BeginPlay()
{
    Health = MaxHealth;   // before Super, so blueprints see full health
    Collision->SetMobility(EComponentMobility::Movable);
    Body->SetMobility(EComponentMobility::Movable);
    Super::BeginPlay();
}

void AFlyBase::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (bIsDead)
    {
        return;
    }

    // left is negative yaw in Unreal
    AddActorWorldRotation(FRotator(0.f, -PendingTurn * TurnRate * DeltaTime, 0.f));

    const FVector MoveDirection = GetActorForwardVector() * PendingForward + FVector::UpVector * PendingClimb;
    AddMovementInput(MoveDirection);

    if (bShowDebug)
    {
        const FVector Start = GetActorLocation();
        const FVector End = Start + MoveDirection * 100.f;
        const float HeadSize = 20.f;
        const float Thickness = 2.f;
        DrawDebugDirectionalArrow(GetWorld(), Start, End, HeadSize, FColor::Green, false, -1.f, 0, Thickness);
    }
}

void AFlyBase::ApplyMove(float Turn, float Forward, float Climb)
{
    PendingTurn = FMath::Clamp(Turn, -1.f, 1.f);
    PendingForward = FMath::Clamp(Forward, -1.f, 1.f);
    PendingClimb = FMath::Clamp(Climb, -1.f, 1.f);
}

void AFlyBase::Escape(FVector Direction)
{
    if (bIsDead || Direction.IsNearlyZero())
    {
        return;
    }

    // cooldown
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastEscapeTime < EscapeCooldown)
    {
        return;
    }
    LastEscapeTime = Now;

    Movement->Velocity = Direction.GetSafeNormal() * EscapeSpeed;
}

float AFlyBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
    AController* EventInstigator, AActor* DamageCauser)
{
    if (bIsDead)
    {
        return 0.f;
    }

    // Super keeps Unreal's damage events working
    const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
    if (ActualDamage <= 0.f)
    {
        return 0.f;
    }

    Health = FMath::Max(Health - ActualDamage, 0.f);

    // point damage knows where it hit
    FVector HitLocation = GetActorLocation();
    if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
    {
        HitLocation = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.ImpactPoint;
    }
    BP_OnDamaged(ActualDamage, HitLocation);

    if (Health <= 0.f)
    {
        HandleDeath();
    }
    return ActualDamage;
}

void AFlyBase::ApplyDamage(float Damage, AActor* DamageCauser,
    const FVector& DamageLocation, const FVector& DamageImpulse)
{
    // send the banana's hits through TakeDamage
    FPointDamageEvent DamageEvent;
    DamageEvent.Damage = Damage;
    DamageEvent.HitInfo.ImpactPoint = DamageLocation;
    DamageEvent.ShotDirection = DamageImpulse.GetSafeNormal();

    if (TakeDamage(Damage, DamageEvent, nullptr, DamageCauser) > 0.f)
    {
        Movement->Velocity += DamageImpulse;   // knockback
    }
}

void AFlyBase::HandleDeath()
{
    if (bIsDead)
    {
        return;
    }
    bIsDead = true;
    Health = 0.f;

    SetActorTickEnabled(false);
    Movement->StopMovementImmediately();
    SetActorEnableCollision(false);
    BP_OnDeath();
    OnFlyDied.Broadcast();
    SetLifeSpan(RemoveAfterDeath);
}

void AFlyBase::ApplyHealing(float Healing, AActor* Healer)
{
    // not used yet, the interface needs it
    if (bIsDead || Healing <= 0.f)
    {
        return;
    }
    Health = FMath::Min(Health + Healing, MaxHealth);
}

void AFlyBase::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
    if (!bIsDead)
    {
        BP_OnDanger(DangerLocation, DangerSource);
    }
}

void AFlyBase::WarnFlies(const UObject* WorldContextObject, FVector Location, float Radius, AActor* DangerSource)
{
    UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
    if (!World || Radius <= 0.f)
    {
        return;
    }

    // find every pawn in the sphere, then keep the flies
    TArray<FOverlapResult> Overlaps;
    World->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius));

    for (const FOverlapResult& Overlap : Overlaps)
    {
        if (AFlyBase* Fly = Cast<AFlyBase>(Overlap.GetActor()))
        {
            Fly->NotifyDanger(Location, DangerSource);
        }
    }
}
