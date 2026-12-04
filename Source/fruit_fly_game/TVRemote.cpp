// TVRemote.cpp

#include "TVRemote.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FlyTV.h"
#include "Kismet/GameplayStatics.h"

ATVRemote::ATVRemote()
{
    Buttons = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Buttons"));
    Buttons->SetMobility(EComponentMobility::Movable);
    Buttons->SetCollisionProfileName(TEXT("BlockAllDynamic"));   // the banana bumps it, swings and the hook hit it
    RootComponent = Buttons;
}

void ATVRemote::BeginPlay()
{
    Super::BeginPlay();

    if (!TV)
    {
        TActorIterator<AFlyTV> It(GetWorld());
        if (It)
        {
            TV = *It;
        }
    }
}

void ATVRemote::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
    bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
    Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

    if (Other && (Other == UGameplayStatics::GetPlayerPawn(this, 0) || Other->GetClass()->GetName().Contains(PresserKeyword)))
    {
        Press();
    }
}

void ATVRemote::ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse)
{
    Press();
}

void ATVRemote::Press()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!TV || Now - LastPressTime < PressCooldown)
    {
        return;
    }
    LastPressTime = Now;
    TV->NextChannel();
}
