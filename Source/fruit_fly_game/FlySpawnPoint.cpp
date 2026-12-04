// FlySpawnPoint.cpp

#include "FlySpawnPoint.h"
#include "Components/SceneComponent.h"
#include "HouseDoor.h"

AFlySpawnPoint::AFlySpawnPoint()
{
    PrimaryActorTick.bCanEverTick = false;
    Spot = CreateDefaultSubobject<USceneComponent>(TEXT("Spot"));
    RootComponent = Spot;
}

bool AFlySpawnPoint::IsRoomOpen() const
{
    return !RoomDoor || RoomDoor->IsOpen();
}
