// SnifferFly: a dodger with a nose. Runs sniffer.bin, the fly brain's smell wiring (4,381 neurons).
// Every few seconds it sniffs the banana (stronger the closer and hungrier it is), and when its chase neurons
// fire, it attacks. so its brain decides when to dive at you, instead of a dice roll.
// it dodges swings with the same brain code as the dodger, but its brain kept little of the vision wiring,
// so it's worse at seeing swings coming.
// measured on sniffer.bin (tools/brainsim.py and the C++): each sniff either fires a burst of ~27 chase spikes or none.
// smell 0.25 Hz -> attacks 15% of sniffs, 0.5 Hz -> 60%, 1 Hz -> 95%. it doesn't steer by which side it smells.

#pragma once

#include "CoreMinimal.h"
#include "DodgerFly.h"
#include "SnifferFly.generated.h"

UCLASS(Abstract, Blueprintable)
class FRUIT_FLY_GAME_API ASnifferFly : public ADodgerFly
{
    GENERATED_BODY()

private:
    float TimeUntilSniff = 0.f;
    bool bSniffing = false;
    float SniffTimeLeft = 0.f;

    /** smells the banana: pokes the smell neurons, harder when it's close and the fly is hungry */
    void StartSniff();

protected:
    virtual void BeginPlay() override;

    // ---- smell ----

    /** farther than this, it can't smell the banana */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Smell", meta = (ClampMin = "1", Units = "cm"))
    float SmellRange = 1200.f;

    /** how strongly it smells the banana (1 = normal). the main tuning knob: lower = it attacks less often */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Smell", meta = (ClampMin = "0"))
    float SmellStrength = 1.f;

    /** shortest time between sniffs */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Smell", meta = (ClampMin = "0.1", Units = "s"))
    float SniffEveryMin = 1.5f;

    /** longest time between sniffs */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Smell", meta = (ClampMin = "0.1", Units = "s"))
    float SniffEveryMax = 3.f;

    /** how long each sniff feeds smell into the brain */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Smell", meta = (ClampMin = "0.01", Units = "s"))
    float SniffTime = 0.1f;

    /** how long it waits for the chase neurons before deciding "not this time" */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Smell", meta = (ClampMin = "0.01", Units = "s"))
    float SniffWindow = 0.2f;

    /** an attack lasts this long if it doesn't get a bite in */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fly|Smell", meta = (ClampMin = "0.1", Units = "s"))
    float AttackTime = 2.f;

public:
    ASnifferFly();

    virtual void Tick(float DeltaTime) override;

    /** a swing takes the brain over (dodging is more urgent than sniffing) */
    virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override;

    virtual FString GetKindName() const override { return TEXT("SNIFFER"); }
};
