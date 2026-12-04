// BananaCross: the banana on a cross above the living room door. bump into it, grapple it or swat it and it
// falls off the wall, and 20 flies pour out from where it hung: half sniffers, half dodgers.
// they join the current generation, so it isn't over until they're dead too. it only falls once,
// then it's a loose thing on the floor you can kick around.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatDamageable.h"
#include "BananaCross.generated.h"

class UStaticMeshComponent;
class AFlyBase;

UCLASS()
class FRUIT_FLY_GAME_API ABananaCross : public AActor, public ICombatDamageable
{
    GENERATED_BODY()

private:
    /** the cross (SM_BananaCross, set by tools/living_room.py). pivot: bottom of the back, against the wall */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cross", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Cross;

    bool bFallen = false;
    bool bSpawning = false;
    float SpawnTimer = 0.f;
    int32 SpawnedSoFar = 0;
    int32 SniffersOut = 0;
    int32 DodgersOut = 0;

    /** where the flies come out: in front of where it hung (worked out at the start, before it can fall) */
    FVector FlySpot = FVector::ZeroVector;

    /** away from the wall it hangs on */
    FVector OutFromWall = FVector::ForwardVector;

    /** off the wall it goes */
    void Knock();

    /** one more fly out */
    void SpawnNextFly();

    /** the fly kinds, from the properties or straight from their Blueprint if those are empty */
    TSubclassOf<AFlyBase> GetKind(bool bSniffer) const;

protected:
    virtual void BeginPlay() override;

    /** the sniffer flies (BP_SnifferFly) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross|Flies")
    TSubclassOf<AFlyBase> SnifferClass;

    /** the dodger flies (BP_DodgerFly) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross|Flies")
    TSubclassOf<AFlyBase> DodgerClass;

    /** how many come out. half sniffers, half dodgers (an odd one is a sniffer) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross|Flies", meta = (ClampMin = "0"))
    int32 FlyCount = 20;

    /** they start coming this long after it falls */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross|Flies", meta = (ClampMin = "0", Units = "s"))
    float FirstFlyDelay = 0.6f;

    /** one fly every this many seconds after that */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross|Flies", meta = (ClampMin = "0.01", Units = "s"))
    float FlyEvery = 0.07f;

    /** they come out this far in front of the wall */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross|Flies", meta = (ClampMin = "0", Units = "cm"))
    float OutFromWallDistance = 300.f;

    /** and spread out this much */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross|Flies", meta = (ClampMin = "0", Units = "cm"))
    float FlySpread = 250.f;

    /** how hard it's knocked off the wall */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross", meta = (ClampMin = "0", Units = "cm/s"))
    float KnockSpeed = 280.f;

    /** anything whose class name has this in it knocks it down when it hits it (BP_Grapple does) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cross")
    FString KnockerKeyword = TEXT("Grapple");

    /** it fell. good spot for a crash sound */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cross", meta = (DisplayName = "On Fell"))
    void BP_OnFell();

public:
    ABananaCross();

    virtual void Tick(float DeltaTime) override;

    /** the banana bumped it, or the grapple hook hit it: down it comes */
    virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
        bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

    /** has it fallen */
    UFUNCTION(BlueprintPure, Category = "Cross")
    bool HasFallen() const { return bFallen; }

    // ---- swats and salt (CombatDamageable): a hit knocks it down too ----

    virtual void ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse) override;
    virtual void HandleDeath() override {}
    virtual void ApplyHealing(float Healing, AActor* Healer) override {}
    virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override {}
};
