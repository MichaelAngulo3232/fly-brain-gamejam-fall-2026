// HouseDoor: a door between two rooms (the kitchen and the living room, the living room and the pantry).
// locked until enough generations are dead, then grappling it swings it open, and it stays open.
// it also tells the flies where the doorway is, so they can chase the banana from room to room.
// place it with its pivot on the hinge: the door runs along +Y from there, the kitchen is on its -X side,
// the living room on its +X side (tools/living_room.py does this).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HouseDoor.generated.h"

class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class FRUIT_FLY_GAME_API AHouseDoor : public AActor
{
    GENERATED_BODY()

private:
    // ---- parts ----

    /** the hinge: the pivot of the whole actor, at the floor */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Root;

    /** turns to open the door */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Swing;

    /** the door itself */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Slab;

    /** handle on the kitchen side */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> HandleKitchen;

    /** handle on the living room side */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> HandleLiving;

    // ---- state ----

    bool bOpen = false;
    float Angle = 0.f;               // how far it's open right now, degrees
    float RattleLeft = 0.f;          // the locked door jiggles for a moment when grappled
    bool bWasUnlocked = false;       // for the "door unlocked" message
    float UnlockCheckTimer = 0.f;
    double LastLockedMessageTime = -1000.0;

    /** generation 1 is dead (or there's no spawner, so nothing to wait for) */
    bool IsUnlocked() const;

    /** a center message on the HUD */
    void ShowMessage(bool bGood, const FString& Title, const FString& Subtitle, float Seconds) const;

protected:
    virtual void BeginPlay() override;

    /** sizes the slab and handles to Door Width / Height / Thickness */
    virtual void OnConstruction(const FTransform& Transform) override;

    /** how far it swings open. negative = into the living room (+X) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (Units = "deg"))
    float OpenAngle = -95.f;

    /** how snappy it swings. higher = faster */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0.1"))
    float SwingSpeed = 3.f;

    /** how many generations have to be dead before it opens */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0"))
    int32 GenerationsToUnlock = 1;

    /** anything whose class name has this in it opens the door when it hits it (BP_Grapple does) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
    FString OpenerKeyword = TEXT("Grapple");

    /** what the messages call the room it opens */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
    FString RoomLabel = TEXT("THE LIVING ROOM");

    /** the room on the door's -X side (the side you come from), by its HouseRoom name. for the flies */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Flies")
    FName BackRoom = TEXT("Kitchen");

    /** the room it opens into (+X side) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Flies")
    FName FrontRoom = TEXT("LivingRoom");

    // ---- size (the old kitchen door) ----

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Size", meta = (ClampMin = "1", Units = "cm"))
    float DoorWidth = 900.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Size", meta = (ClampMin = "1", Units = "cm"))
    float DoorHeight = 1900.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Size", meta = (ClampMin = "1", Units = "cm"))
    float DoorThickness = 60.f;

    /** the wall the door sits in: its middle is this far along +X from the hinge, and it's this thick */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Size", meta = (Units = "cm"))
    float WallMiddle = 30.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Size", meta = (ClampMin = "1", Units = "cm"))
    float WallThickness = 100.f;

    // ---- flies ----

    /** flies cross the doorway this high above the floor (the doorway is Door Height tall) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Flies", meta = (Units = "cm"))
    float FlyCrossingHeight = 1100.f;

    /** flies line up this far in front of the doorway before going through */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Flies", meta = (ClampMin = "0", Units = "cm"))
    float FlyLineUpDistance = 400.f;

    /** the door opened */
    UFUNCTION(BlueprintImplementableEvent, Category = "Door", meta = (DisplayName = "On Opened"))
    void BP_OnOpened();

    /** grappled while still locked */
    UFUNCTION(BlueprintImplementableEvent, Category = "Door", meta = (DisplayName = "On Locked Rattle"))
    void BP_OnLockedRattle();

public:
    AHouseDoor();

    virtual void Tick(float DeltaTime) override;

    /** the grapple hook hit it: open, if generation 1 is dead */
    virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
        bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

    /** opens it if it's unlocked, otherwise rattles it. true if it's open now */
    UFUNCTION(BlueprintCallable, Category = "Door")
    bool TryOpen();

    /** testing (console command Fly.OpenDoor): opens it even if it's still locked */
    void ForceOpen();

    /** is it open (it stays open once it is) */
    UFUNCTION(BlueprintPure, Category = "Door")
    bool IsOpen() const { return bOpen; }

    // ---- for the flies (UFlyHouseSubsystem) ----

    /** which side of the wall a point is on: -1 kitchen, +1 living room, 0 in the wall / doorway */
    int32 GetSide(const FVector& WorldPoint) const;

    /** a spot in the open air in front of the doorway on that side (-1 or +1), at fly height */
    FVector GetPassPoint(int32 Side) const;

    /** how far a point is from the middle of the wall, + toward the living room */
    float GetWallDistance(const FVector& WorldPoint) const;

    /** points from the kitchen into the living room */
    FVector GetWallNormal() const { return GetActorForwardVector(); }

    /** half the wall's thickness */
    float GetWallHalfThickness() const { return WallThickness * 0.5f; }

    /** the rooms on either side (HouseRoom names) */
    FName GetBackRoom() const { return BackRoom; }
    FName GetFrontRoom() const { return FrontRoom; }

    /** the middle of the doorway, at fly height */
    FVector GetDoorwayCenter() const { return GetPassPoint(0); }
};
