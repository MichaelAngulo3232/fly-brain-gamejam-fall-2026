// KitchenFridge.cpp

#include "KitchenFridge.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"

AKitchenFridge::AKitchenFridge()
{
    PrimaryActorTick.bCanEverTick = true;   // the door animates in Tick
    Tags.Add(FName(TEXT("Grapple")));       // BP_Grapple only sticks to things tagged Grapple

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Root->SetMobility(EComponentMobility::Movable);
    RootComponent = Root;

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(Root);
    Body->SetMobility(EComponentMobility::Movable);

    // front right corner of the fridge, where the door is hinged (the front faces -Y)
    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
    Hinge->SetupAttachment(Root);
    Hinge->SetMobility(EComponentMobility::Movable);
    Hinge->SetRelativeLocation(FVector(375.f, -390.f, 600.f));

    Door = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Door"));
    Door->SetupAttachment(Hinge);
    Door->SetMobility(EComponentMobility::Movable);

    InsideLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("InsideLight"));
    InsideLight->SetupAttachment(Root);
    InsideLight->SetMobility(EComponentMobility::Movable);
    InsideLight->SetRelativeLocation(FVector(0.f, -50.f, 1680.f));
    InsideLight->SetLightColor(FLinearColor(0.80f, 0.90f, 1.0f));
    InsideLight->SetAttenuationRadius(1400.f);
    InsideLight->SetVisibility(false);
}

void AKitchenFridge::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // ease the door toward open or shut
    const float Target = bOpen ? OpenAngle : 0.f;
    DoorAngle = FMath::FInterpTo(DoorAngle, Target, DeltaTime, DoorSpeed);
    Hinge->SetRelativeRotation(FRotator(0.f, DoorAngle, 0.f));   // + yaw swings the door out toward the room

    if (bOpen && AutoCloseDelay > 0.f)
    {
        TimeOpen += DeltaTime;
        if (TimeOpen >= AutoCloseDelay)
        {
            Close();
        }
    }
}

void AKitchenFridge::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
    bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
    Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

    if (Other && Other->GetClass()->GetName().Contains(OpenerKeyword))
    {
        Open();
    }
}

void AKitchenFridge::Open()
{
    TimeOpen = 0.f;   // grappling it again keeps it open longer
    if (bOpen)
    {
        return;
    }
    bOpen = true;
    InsideLight->SetVisibility(true);
    BP_OnOpened();
}

void AKitchenFridge::Close()
{
    if (!bOpen)
    {
        return;
    }
    bOpen = false;
    InsideLight->SetVisibility(false);
    BP_OnClosed();
}
