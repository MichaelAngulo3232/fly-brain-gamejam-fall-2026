// FlySpawnPoint: where one generation of flies comes from (generation 1 by the kitchen window, generation 2 by the
// living room window, generation 3 and the boss in the pantry). the FlySpawner sends each generation from its point.
// if the point has a Room Door, that generation waits until the door is open (so flies never spawn shut in a room
// the banana can't get into). no point for a generation = the FlySpawner's own spot, like before.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlySpawnPoint.generated.h"

class AHouseDoor;
class USceneComponent;

UCLASS()
class FRUIT_FLY_GAME_API AFlySpawnPoint : public AActor
{
    GENERATED_BODY()

private:
    UPROPERTY(VisibleAnywhere, Category = "Spawn")
    TObjectPtr<USceneComponent> Spot;

protected:
    /** which generation comes from here (1 = the first) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "1"))
    int32 Generation = 1;

    /** they appear anywhere within this far of the point (keep it in open air) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0", Units = "cm"))
    float Radius = 300.f;

    /** the door into this point's room. the generation waits until it's open. empty = no waiting */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
    TObjectPtr<AHouseDoor> RoomDoor;

    /** the boss of this generation comes out here too, this far above the point */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (Units = "cm"))
    float BossHeight = 300.f;

public:
    AFlySpawnPoint();

    int32 GetGeneration() const { return Generation; }
    float GetRadius() const { return Radius; }

    /** the door into the room is open (or there's no door to wait for) */
    bool IsRoomOpen() const;

    /** where the boss appears */
    FVector GetBossSpot() const { return GetActorLocation() + FVector(0.0, 0.0, BossHeight); }
};
