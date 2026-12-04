// FlyBrainComponent: one fly's neurons. Loads a brain file from Content/Brains (made by tools/build_brains.py)
// and runs it with exactly the same math as tools/brainsim.py, so what the Python checks test is what the game runs.
// Runs on the game thread, and only while a decision is going: idle flies do no brain work.
// Console command to check it in Unreal: Fly.TestDodgerBrain

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FlyBrainComponent.generated.h"

// ---- BRAIN CORE TYPES START (plain C++, also compiled by the standalone test) ----

/** which side of the fly */
enum class EFlyBrainSide : uint8
{
    Left,
    Right
};

/** what the game feeds into the brain */
enum class EFlyBrainSense : uint8
{
    Looming,    // something coming at it (LC4 + LPLC2 looming detectors)
    Smell       // fruit smell (ORN_DM1-4 + ORN_VA2 smell neurons)
};

/** a brain file's neurons and connections. read-only once loaded, shared by every fly that uses the same file */
struct FFlyBrainWiring
{
    int32 NumNeurons = 0;
    TArray<uint32> Offsets;          // neuron i's connections are Offsets[i] .. Offsets[i + 1] - 1
    TArray<int32> Targets;           // who each connection goes to
    TArray<float> Push;              // how hard each connection pushes (synapse count x mV per synapse, signed)
    TArray<int32> InputSlots[2][2];  // [sense][side]: the neurons each sense pokes (looming / smell, left / right)
    TArray<int8> GiantFiberSide;     // per neuron: 0 = left giant fiber (escape), 1 = right, -1 = neither
    TArray<int8> ChaseSide;          // per neuron: 0 = left chase neuron, 1 = right, -1 = neither
    TArray<uint8> IsLoom;            // per neuron: 1 = a looming detector (either side)
    TArray<uint8> IsSmell;           // per neuron: 1 = a fruit smell neuron (either side)
};

/** one fly's neurons right now (same names as brainsim.py) */
struct FFlyBrainState
{
    TArray<float> Voltage;           // v
    TArray<float> Synaptic;          // g: incoming synaptic push
    TArray<float> Refractory;        // time left before it can fire again
    TArray<float> Ammo;              // 1 = full strength
    TArray<float> LastSpikeMs;       // when it last fired
    TArray<float> Travelling;        // spikes still on their way: DelaySteps rows of NumNeurons
    int64 StepCount = 0;

    // the current poke
    EFlyBrainSense PokeSense = EFlyBrainSense::Looming;
    float PokeChancePerStep[2] = { 0.f, 0.f };   // [side]: each input neuron's chance to get a spike this step
    int32 PokeStepsLeft = 0;

    // what came out (counted since the poke started)
    int32 GiantFiberSpikes[2] = { 0, 0 };
    int32 ChaseSpikes[2] = { 0, 0 };
    int32 LoomSpikes = 0;            // looming detector spikes (both sides), for the brain picture
    int32 SmellSpikes = 0;           // smell neuron spikes (both sides), for the brain picture
};

// ---- BRAIN CORE TYPES END ----

UCLASS(ClassGroup = (Fly), meta = (BlueprintSpawnableComponent))
class FRUIT_FLY_GAME_API UFlyBrainComponent : public UActorComponent
{
    GENERATED_BODY()

private:
    /** the loaded brain file (shared) */
    TSharedPtr<const FFlyBrainWiring> Wiring;

    /** this fly's neurons */
    FFlyBrainState State;

    /** brain steps left before it goes idle again */
    int32 RunStepsLeft = 0;

    /** brain time owed from earlier frames (less than one step) */
    double LeftoverMs = 0.0;

    FRandomStream Random;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

public:
    UFlyBrainComponent();

    /** loads Content/Brains/FileName (only read from disk once, then shared). false if it couldn't */
    bool LoadBrain(const FString& FileName);

    /** a brain file is loaded */
    bool IsLoaded() const { return Wiring.IsValid(); }

    /** how many neurons the loaded brain has (0 if none) */
    int32 GetNeuronCount() const { return Wiring.IsValid() ? Wiring->NumNeurons : 0; }

    /** fresh brain at rest, then pokes Sense's neurons at LeftHz / RightHz (input spikes per second per neuron)
     *  for PokeMs. keeps thinking for RunMs, then goes idle */
    void StartPoke(EFlyBrainSense Sense, float LeftHz, float RightHz, float PokeMs, float RunMs);

    /** StartPoke with looming on one side */
    void StartLooming(EFlyBrainSide Side, float RateHz, float PokeMs, float RunMs);

    /** this brain has neurons for Sense (the dodger has no smell neurons, the sniffer no looming detectors) */
    bool CanSense(EFlyBrainSense Sense) const;

    /** stop thinking now (go idle) */
    void Stop();

    /** still thinking */
    bool IsRunning() const { return RunStepsLeft > 0; }

    /** giant fiber (escape neuron) spikes on Side since the last poke */
    int32 GetGiantFiberSpikes(EFlyBrainSide Side) const;

    /** chase neuron spikes on Side since the last poke */
    int32 GetChaseSpikes(EFlyBrainSide Side) const;

    /** looming detector spikes (both sides) since the last poke */
    int32 GetLoomSpikes() const { return State.LoomSpikes; }

    /** smell neuron spikes (both sides) since the last poke */
    int32 GetSmellSpikes() const { return State.SmellSpikes; }

    /** runs Ms of brain time right now instead of spread over frames (for the test command) */
    void RunNow(float Ms);
};
