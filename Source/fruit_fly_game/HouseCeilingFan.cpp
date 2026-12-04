// HouseCeilingFan.cpp

#include "HouseCeilingFan.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"

AHouseCeilingFan::AHouseCeilingFan()
{
    PrimaryActorTick.bCanEverTick = true;   // turns the blades
    Tags.Add(FName(TEXT("Grapple")));       // BP_Grapple sticks to it

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionProfileName(TEXT("BlockAll"));
    Body->SetCastShadow(false);   // its light sits right under the motor: a shadow from it would black out the ceiling
    RootComponent = Body;

    // the blades only look solid: they'd teleport into the banana every frame as they turn
    Blades = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blades"));
    Blades->SetupAttachment(Body);
    Blades->SetMobility(EComponentMobility::Movable);
    Blades->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Blades->SetCastShadow(false);   // a spinning shadow from the light right under it would strobe
    Blades->SetRelativeLocation(FVector(0.f, 0.f, 125.f));   // the blade plane, on the motor (SM_FanBody)

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
    Light->SetupAttachment(Body);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocation(FVector(0.f, 0.f, 30.f));      // inside the glass bowl
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetIntensity(1600.f);
    Light->SetAttenuationRadius(5200.f);
    Light->SetSourceRadius(80.f);
    Light->SetUseTemperature(true);
    Light->SetTemperature(4000.f);   // neutral white, not orange
    Light->SetCastShadows(true);
}

void AHouseCeilingFan::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    Blades->AddLocalRotation(FRotator(0.f, SpinSpeed * DeltaTime, 0.f));
}
