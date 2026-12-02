// KitchenFridge: the fridge. when the grapple hook hits it, the door swings open and the light inside turns on.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KitchenFridge.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/** fridge with a door on a hinge. tagged "Grapple" so the hook sticks to it */
UCLASS(Blueprintable)
class FRUIT_FLY_GAME_API AKitchenFridge : public AActor
{
    GENERATED_BODY()

private:
    // ---- parts ----

    /** gives the fridge a spot in the level (bottom center) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Root;

    /** the box, shelves and food */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Body;

    /** the door turns around this (front right corner) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Hinge;

    /** the door. its mesh pivot is the hinge edge */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Door;

    /** cold light, only on while the door is open */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UPointLightComponent> InsideLight;

    // ---- state ----

    bool bOpen = false;
    float DoorAngle = 0.f;      // where the door is right now, degrees
    float TimeOpen = 0.f;       // seconds since it opened

protected:
    /** how far the door swings open */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge", meta = (ClampMin = "0", ClampMax = "170", Units = "deg"))
    float OpenAngle = 100.f;

    /** how snappy the door is. higher = faster */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge", meta = (ClampMin = "0.1"))
    float DoorSpeed = 5.f;

    /** closes by itself after this long. 0 = stays open */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge", meta = (ClampMin = "0", Units = "s"))
    float AutoCloseDelay = 6.f;

    /** anything whose class name has this in it opens the door when it hits the fridge (BP_Grapple does) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge")
    FString OpenerKeyword = TEXT("Grapple");

    /** runs when the door opens. hook up cold healing etc. here */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fridge", meta = (DisplayName = "On Opened"))
    void BP_OnOpened();

    /** runs when the door closes */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fridge", meta = (DisplayName = "On Closed"))
    void BP_OnClosed();

public:
    AKitchenFridge();

    virtual void Tick(float DeltaTime) override;

    /** something bumped into the fridge: if it's the grapple hook, open up */
    virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
        bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

    /** swing the door open (grappling it again keeps it open longer) */
    UFUNCTION(BlueprintCallable, Category = "Fridge")
    void Open();

    /** swing the door shut */
    UFUNCTION(BlueprintCallable, Category = "Fridge")
    void Close();

    /** is the door open */
    UFUNCTION(BlueprintPure, Category = "Fridge")
    bool IsOpen() const { return bOpen; }
};
