// HouseBouncePad: the couch's seat cushions. jump onto them and they squash and throw the banana back up,
// higher the harder it lands (like every kid on every couch). walking onto them gently doesn't bounce,
// so the banana can still sit there. tools/living_room.py puts one on the couch with SM_CouchSeat.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HouseBouncePad.generated.h"

class UStaticMeshComponent;

UCLASS()
class FRUIT_FLY_GAME_API AHouseBouncePad : public AActor
{
    GENERATED_BODY()

private:
    /** the cushions: what the banana lands on (and what squashes). pivot at the bottom */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounce", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Cushion;

    /** the banana was in the air last frame, and how fast it was coming down (cm/s, positive = down) */
    bool bWasFalling = false;
    float LastFallSpeed = 0.f;

    /** squash spring: how squashed the cushion is (0 = normal, 1 = flat) and how fast that's changing */
    float Squash = 0.f;
    float SquashSpeed = 0.f;

    /** the cushion's size as placed (the squash scales from this) */
    FVector PlacedScale = FVector::OneVector;

protected:
    virtual void BeginPlay() override;

    /** a landing slower than this doesn't bounce (so the banana can still sit down) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounce", meta = (ClampMin = "0", Units = "cm/s"))
    float MinLandingSpeed = 320.f;

    /** how much of the landing speed comes back as the bounce (1 = all of it) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounce", meta = (ClampMin = "0", ClampMax = "2"))
    float Springiness = 1.05f;

    /** the weakest bounce */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounce", meta = (ClampMin = "0", Units = "cm/s"))
    float MinBounce = 950.f;

    /** the strongest bounce */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounce", meta = (ClampMin = "0", Units = "cm/s"))
    float MaxBounce = 1650.f;

    /** how flat the cushions squash on a hard landing (0.3 = to 70% of their height) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounce", meta = (ClampMin = "0", ClampMax = "0.9"))
    float MaxSquash = 0.3f;

    /** bounced. good spot for a boing */
    UFUNCTION(BlueprintImplementableEvent, Category = "Bounce", meta = (DisplayName = "On Bounce"))
    void BP_OnBounce(float BounceSpeed);

public:
    AHouseBouncePad();

    virtual void Tick(float DeltaTime) override;
};
