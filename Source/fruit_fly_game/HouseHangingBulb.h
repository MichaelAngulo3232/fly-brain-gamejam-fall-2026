// HouseHangingBulb: the pantry's one light, a bare bulb on a cord. bump it, grapple it, or let a fly (or the boss)
// fly into it and it swings like a pendulum, so the shadows sway around the room. it settles down by itself.
// place it with its pivot on the ceiling (tools/living_room.py does this).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HouseHangingBulb.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;

UCLASS()
class FRUIT_FLY_GAME_API AHouseHangingBulb : public AActor
{
    GENERATED_BODY()

private:
    /** where the cord hangs from (the ceiling) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Mount;

    /** turns to swing everything below it */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Swing;

    /** the cord (SM_BulbCord, 1 m long, hanging down from its pivot: stretched to Cord Length) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Cord;

    /** the socket and glowing bulb (SM_Bulb, pivot at the top of the socket) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Bulb;

    /** the light, in the bulb */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UPointLightComponent> Light;

    /** swing angles (degrees) and how fast they're changing */
    FVector2D Angle = FVector2D::ZeroVector;
    FVector2D AngleSpeed = FVector2D::ZeroVector;
    double LastKickTime = -1000.0;

protected:
    /** how far down the bulb hangs from the ceiling */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (ClampMin = "10", Units = "cm"))
    float CordLength = 700.f;

    /** how hard a bump swings it */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (ClampMin = "0", Units = "deg/s"))
    float KickSpeed = 45.f;

    /** how fast the swinging dies down (bigger = sooner) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (ClampMin = "0"))
    float Damping = 0.25f;

    /** it never swings farther than this */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (ClampMin = "0", ClampMax = "80", Units = "deg"))
    float MaxAngle = 35.f;

    /** where the light sits below the top of the socket */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bulb", meta = (Units = "cm"))
    float LightDrop = 70.f;

public:
    AHouseHangingBulb();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaTime) override;

    /** bumped: swing away from whatever hit it */
    virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
        bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

    /** give it a push along Direction (world, sideways) */
    UFUNCTION(BlueprintCallable, Category = "Bulb")
    void Kick(FVector Direction);
};
