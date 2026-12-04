// HouseCeilingFan: the living room's ceiling fan. the blades turn, the light in its glass bowl lights the room,
// and it's tagged "Grapple": hook it from anywhere in the room and swing. the blades never push the banana around.
// tools/living_room.py places it and sets its meshes.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HouseCeilingFan.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

UCLASS()
class FRUIT_FLY_GAME_API AHouseCeilingFan : public AActor
{
    GENERATED_BODY()

private:
    /** canopy, downrod, motor and light bowl (SM_FanBody). pivot at the bottom of the bowl */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fan", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Body;

    /** the blades (SM_FanBlades), spinning around the motor */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fan", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Blades;

    /** warm light inside the glass bowl */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fan", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UPointLightComponent> Light;

protected:
    /** blade speed */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fan", meta = (Units = "deg/s"))
    float SpinSpeed = 120.f;

public:
    AHouseCeilingFan();

    virtual void Tick(float DeltaTime) override;
};
