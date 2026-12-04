// HouseRoom.cpp

#include "HouseRoom.h"
#include "Components/BoxComponent.h"
#include "FlyHouseSubsystem.h"

AHouseRoom::AHouseRoom()
{
    PrimaryActorTick.bCanEverTick = false;

    Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
    Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // just a marker, nothing bumps into it
    Bounds->SetGenerateOverlapEvents(false);
    Bounds->SetCanEverAffectNavigation(false);
    Bounds->InitBoxExtent(FVector(500.f, 500.f, 500.f));
    Bounds->ShapeColor = FColor(80, 200, 255);
    RootComponent = Bounds;
}

void AHouseRoom::BeginPlay()
{
    Super::BeginPlay();
    if (UFlyHouseSubsystem* House = UFlyHouseSubsystem::Get(this))
    {
        House->AddRoom(this);
    }
}

FBox AHouseRoom::GetBox() const
{
    const FVector Middle = Bounds->GetComponentLocation();
    const FVector Half = Bounds->GetScaledBoxExtent();
    return FBox(Middle - Half, Middle + Half);
}

bool AHouseRoom::Contains(const FVector& WorldPoint, float Margin) const
{
    return GetBox().ExpandBy(Margin).IsInsideOrOn(WorldPoint);
}

FVector AHouseRoom::GetRescueSpot() const
{
    const FBox Box = GetBox();
    const FVector Middle = Box.GetCenter();
    return FVector(Middle.X, Middle.Y, FMath::Min(Box.Min.Z + RescueHeight, Box.Max.Z - 100.0));
}
