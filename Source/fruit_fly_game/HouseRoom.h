// HouseRoom: marks one room of the house (the kitchen, the living room, the pantry) with a box.
// flies use the rooms to find their way: to get to the banana in another room they fly from door to door.
// lost flies get put back in the middle of the banana's room. tools/living_room.py places one per room.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HouseRoom.generated.h"

class UBoxComponent;

UCLASS()
class FRUIT_FLY_GAME_API AHouseRoom : public AActor
{
    GENERATED_BODY()

private:
    /** the room's inside, floor to ceiling */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UBoxComponent> Bounds;

protected:
    virtual void BeginPlay() override;

    /** the room's name. the doors say which rooms they join by these names */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room")
    FName RoomName = TEXT("Room");

    /** lost flies get put back this high above the floor, in the middle of the room (open air, above the furniture) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Room", meta = (Units = "cm"))
    float RescueHeight = 1100.f;

public:
    AHouseRoom();

    FName GetRoomName() const { return RoomName; }

    /** the room's box in the world */
    FBox GetBox() const;

    /** is this point in the room (Margin cm of slack all around) */
    bool Contains(const FVector& WorldPoint, float Margin = 0.f) const;

    /** a free spot in the middle of the room, for lost flies */
    FVector GetRescueSpot() const;
};
