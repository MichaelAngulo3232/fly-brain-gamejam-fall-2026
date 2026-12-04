// FlyHouseSubsystem: what the flies need to know about the house, so they don't fly into walls.
//  - rooms (HouseRoom) joined by doors (HouseDoor): to chase the banana into another room, a fly flies to the door
//    that leads there, through it, and on to the next door if there's another room in between
//  - a banana shut in the fridge (KitchenFridge): they can't get at it, so they huddle outside the door
// the doors, rooms and fridge sign themselves up here when the game starts.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FlyHouseSubsystem.generated.h"

class AHouseDoor;
class AHouseRoom;
class AKitchenFridge;

UCLASS()
class FRUIT_FLY_GAME_API UFlyHouseSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

private:
    TArray<TWeakObjectPtr<AHouseDoor>> Doors;
    TArray<TWeakObjectPtr<AHouseRoom>> Rooms;
    TArray<TWeakObjectPtr<AKitchenFridge>> Fridges;

    /** the room this point is in (null in a doorway, a wall, or outside) */
    const AHouseRoom* FindRoom(const FVector& Point) const;

    /** the first door to go through to get from room From to room To (open doors only). null = no way through */
    const AHouseDoor* FirstDoorOnTheWay(FName From, FName To) const;

    /** the old way, for levels without rooms: straight through the wall plane of any open door between the two */
    FVector GetRouteStepByWalls(const FVector& From, const FVector& Goal) const;

public:
    /** the house helper for this object's world. null if there's no world */
    static UFlyHouseSubsystem* Get(const UObject* WorldContext);

    void AddDoor(AHouseDoor* Door);
    void AddRoom(AHouseRoom* Room);
    void AddFridge(AKitchenFridge* Fridge);

    /** where a fly at FlyLocation should go to get the banana: outside the door of the closed fridge the banana
     *  hides in (unless the fly is shut in there with it), or the banana itself */
    FVector GetChaseSpot(const FVector& FlyLocation, const FVector& BananaLocation) const;

    /** the next point to fly at on the way to Goal: Goal itself, or the next doorway when Goal is in another room */
    FVector GetRouteStep(const FVector& From, const FVector& Goal) const;

    /** false when Victim is shut in a closed fridge and the fly is outside it (no biting through the walls) */
    bool CanReach(const FVector& FlyLocation, const AActor* Victim) const;

    /** Point, kept in Anchor's room (or on Anchor's side of every door's wall when there are no rooms).
     *  keeps new flies from appearing in a wall or the next room */
    FVector KeepOnSide(const FVector& Anchor, const FVector& Point) const;

    /** a free spot in the banana's room to put a lost fly back. false = no rooms or doors to go by */
    bool FindRescueSpot(const FVector& From, const FVector& BananaLocation, FVector& OutSpot) const;
};
