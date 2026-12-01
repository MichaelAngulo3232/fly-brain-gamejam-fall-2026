// FlyBase: the body every fly shares. make a child blueprint, never place this one.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CombatDamageable.h"
#include "FlyBase.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UFloatingPawnMovement;

/** fires when a fly dies */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFlyDied);

/** parent of every fly */
UCLASS(Abstract, Blueprintable)
class FRUIT_FLY_GAME_API AFlyBase : public APawn, public ICombatDamageable
{
    GENERATED_BODY()

private:
    // ---- parts ----

    /** hitbox */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fly|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USphereComponent> Collision;

    /** mesh */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fly|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Body;

    /** flying movement, set top speed here */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fly|Parts", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UFloatingPawnMovement> Movement;

    // ---- state ----

    float PendingTurn = 0.f;      // saved by ApplyMove
    float PendingForward = 0.f;
    float PendingClimb = 0.f;
    double LastEscapeTime = -1000.0;
    bool bIsDead = false;

protected:
    virtual void BeginPlay() override;

    // ---- settings ----

    /** starting health */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Health", meta = (ClampMin = "1"))
    float MaxHealth = 10.f;

    /** current health */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Fly|Health")
    float Health = 0.f;

    /** seconds before a dead fly disappears */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Health", meta = (ClampMin = "0.1", Units = "s"))
    float RemoveAfterDeath = 1.5f;

    /** turn speed */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Movement", meta = (ClampMin = "0", Units = "deg/s"))
    float TurnRate = 180.f;

    /** escape speed */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Movement", meta = (ClampMin = "0", Units = "cm/s"))
    float EscapeSpeed = 1500.f;

    /** escape cooldown */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Movement", meta = (ClampMin = "0", Units = "s"))
    float EscapeCooldown = 1.f;

    /** show move arrow */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Debug")
    bool bShowDebug = false;

    // ---- blueprint events ----

    /** got hit */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fly", meta = (DisplayName = "On Damaged"))
    void BP_OnDamaged(float Damage, FVector HitLocation);

    /** died */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fly", meta = (DisplayName = "On Death"))
    void BP_OnDeath();

    /** swing incoming */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fly", meta = (DisplayName = "On Danger"))
    void BP_OnDanger(FVector DangerLocation, AActor* DangerSource);

public:
    AFlyBase();

    virtual void Tick(float DeltaTime) override;

    // ---- moving ----

    /** turn, forward, climb: -1 to 1. turn 1 = left */
    UFUNCTION(BlueprintCallable, Category = "Fly")
    void ApplyMove(float Turn, float Forward, float Climb = 0.f);

    /** escape jump */
    UFUNCTION(BlueprintCallable, Category = "Fly")
    void Escape(FVector Direction);

    /** is it dead */
    UFUNCTION(BlueprintPure, Category = "Fly")
    bool IsDead() const { return bIsDead; }

    /** fires on death */
    UPROPERTY(BlueprintAssignable, Category = "Fly")
    FOnFlyDied OnFlyDied;

    // ---- damage ----

    virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
        AController* EventInstigator, AActor* DamageCauser) override;

    virtual void ApplyDamage(float Damage, AActor* DamageCauser,
        const FVector& DamageLocation, const FVector& DamageImpulse) override;

    virtual void HandleDeath() override;

    virtual void ApplyHealing(float Healing, AActor* Healer) override;

    virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override;

    // ---- weapons ----

    /** scare every fly within Radius of Location, same as a swing does. for salt shots */
    UFUNCTION(BlueprintCallable, Category = "Fly|Weapons", meta = (WorldContext = "WorldContextObject"))
    static void WarnFlies(const UObject* WorldContextObject, FVector Location, float Radius, AActor* DangerSource);
};
