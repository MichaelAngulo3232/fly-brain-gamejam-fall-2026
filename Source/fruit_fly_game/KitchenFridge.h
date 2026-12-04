// KitchenFridge: the fridge. grapple it, or walk into its door, and the door swings open and the light inside turns on.
// the banana can climb in and stand on the shelves. inside, the cold slowly brings its ripeness back.
// with the door shut it's hidden: flies can't bite through the walls, so they huddle outside the door,
// and if it stays in there too long they pry the door open.
// walking toward the door from inside pushes it open again.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KitchenFridge.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UBoxComponent;

/** fridge with a door on a hinge and a walk-in inside. tagged "Grapple" so the hook sticks to it */
UCLASS(Blueprintable)
class FRUIT_FLY_GAME_API AKitchenFridge : public AActor
{
    GENERATED_BODY()

private:
    // ---- parts ----

    /** gives the fridge a spot in the level (bottom center) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Root;

    /** the box, shelves and food. looks only: the Walls boxes below are what you bump into and stand on */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Body;

    /** the door turns around this (front right corner) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Hinge;

    /** the door. its mesh pivot is the hinge edge */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Door;

    /** cold light, on while the door is open or the banana is inside */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UPointLightComponent> InsideLight;

    /** invisible collision: side walls, back, top, freezer, crisper drawer, the 3 glass shelves and the food on them.
     *  measured off SM_FridgeBody, so the banana can walk in and stand on every shelf */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fridge|Parts", meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UBoxComponent>> Walls;

    // ---- state ----

    bool bOpen = false;
    float DoorAngle = 0.f;          // where the door is right now, degrees
    float TimeOpen = 0.f;           // seconds since it opened
    float JammedFor = 0.f;          // the flies pried it open: it can't close again for this long
    bool bBananaInside = false;     // the banana is standing inside right now
    float PushingOutFor = 0.f;      // the banana has been walking toward the closed door from inside this long
    bool bHidden = false;           // inside with the door shut
    float HiddenFor = 0.f;          // seconds hidden with flies waiting outside (the pry clock)
    bool bRattling = false;         // the flies are working on the door
    int32 FliesOutside = 0;         // live flies near the door, counted 4 times a second while hidden
    float FlyCountTimer = 0.f;
    double LastColdMessageTime = -1000.0;

    /** the banana shut in here right now (null when nothing's hidden) */
    TWeakObjectPtr<AActor> HiddenBanana;

    /** true if closing now would swing the door into Banana (it's in the doorway or right in front) */
    bool IsInDoorsWay(const APawn* Banana) const;

    /** the flies got the door open */
    void PriedOpen();

    /** a center message on the HUD */
    void ShowMessage(bool bCold, const FString& Title, const FString& Subtitle, float Seconds) const;

protected:
    virtual void BeginPlay() override;

    /** how far the door swings open */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge", meta = (ClampMin = "0", ClampMax = "170", Units = "deg"))
    float OpenAngle = 100.f;

    /** how snappy the door is. higher = faster */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge", meta = (ClampMin = "0.1"))
    float DoorSpeed = 5.f;

    /** closes by itself after this long. 0 = stays open */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge", meta = (ClampMin = "0", Units = "s"))
    float AutoCloseDelay = 6.f;

    /** with the banana inside, the door swings shut after this long (so it can hide). 0 = never with it inside */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge|Walk In", meta = (ClampMin = "0", Units = "s"))
    float InsideCloseDelay = 2.f;

    /** anything whose class name has this in it opens the door when it hits the fridge (BP_Grapple does) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge")
    FString OpenerKeyword = TEXT("Grapple");

    /** cold healing: share of the banana's full ripeness it gets back per second inside (0.025 = 2.5% a second) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge|Walk In", meta = (ClampMin = "0", ClampMax = "1"))
    float ColdHealPerSecond = 0.025f;

    /** hidden this long (with flies waiting outside) and the flies pry the door open */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge|Walk In", meta = (ClampMin = "1", Units = "s"))
    float PryOpenAfter = 10.f;

    /** the door rattles for this long before it gives (the warning) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge|Walk In", meta = (ClampMin = "0", Units = "s"))
    float RattleTime = 3.f;

    /** after the flies pry it open it stays open this long */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge|Walk In", meta = (ClampMin = "0", Units = "s"))
    float JamTime = 6.f;

    /** flies huddle this far in front of the closed door */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge|Walk In", meta = (ClampMin = "0", Units = "cm"))
    float HuddleDistance = 300.f;

    /** a fly this close to the huddle spot counts as waiting outside (the pry clock only runs with one there) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fridge|Walk In", meta = (ClampMin = "0", Units = "cm"))
    float HuddleRadius = 900.f;

    /** runs when the door opens. hook up sounds here */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fridge", meta = (DisplayName = "On Opened"))
    void BP_OnOpened();

    /** runs when the door closes */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fridge", meta = (DisplayName = "On Closed"))
    void BP_OnClosed();

    /** runs when the flies pry the door open */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fridge", meta = (DisplayName = "On Pried Open"))
    void BP_OnPriedOpen();

public:
    AKitchenFridge();

    virtual void Tick(float DeltaTime) override;

    /** something bumped into the fridge: the grapple hook, or the banana walking into the door, opens it */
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

    /** the banana is shut in with the door closed */
    UFUNCTION(BlueprintPure, Category = "Fridge")
    bool IsBananaHidden() const { return bHidden; }

    /** who's shut in (null when nothing is) */
    const AActor* GetHiddenBanana() const { return HiddenBanana.Get(); }

    /** is this point inside the fridge (the part with the shelves) */
    bool IsInside(const FVector& WorldPoint) const;

    /** where flies wait while the banana hides: in front of the door */
    FVector GetHuddlePoint() const;
};
