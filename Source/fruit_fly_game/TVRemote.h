// TVRemote: the remote on the coffee table. bump into it, land on it, grapple it or swat it and the TV
// (FlyTV) changes channel. tools/living_room.py places it and links it to the TV.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatDamageable.h"
#include "TVRemote.generated.h"

class UStaticMeshComponent;
class AFlyTV;

UCLASS()
class FRUIT_FLY_GAME_API ATVRemote : public AActor, public ICombatDamageable
{
    GENERATED_BODY()

private:
    /** the remote (SM_Remote) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Remote", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Buttons;

    double LastPressTime = -1000.0;

    /** next channel, at most once per Press Cooldown */
    void Press();

protected:
    virtual void BeginPlay() override;

    /** the TV it controls (empty = the first TV in the level) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Remote")
    TObjectPtr<AFlyTV> TV;

    /** one channel per press, even if the banana stands on the buttons */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Remote", meta = (ClampMin = "0", Units = "s"))
    float PressCooldown = 0.8f;

    /** anything whose class name has this in it presses it when it hits it (BP_Grapple does) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Remote")
    FString PresserKeyword = TEXT("Grapple");

public:
    ATVRemote();

    /** the banana or the grapple hook hit it */
    virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
        bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

    // ---- swats and salt (CombatDamageable): a hit presses it too ----

    virtual void ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse) override;
    virtual void HandleDeath() override {}
    virtual void ApplyHealing(float Healing, AActor* Healer) override {}
    virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override {}
};
