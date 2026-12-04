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

/** a brain file's neurons and connections. read-only once loaded, shared by every fly that uses the same file */
struct FFlyBrainWiring
{
    int32 NumNeurons = 0;
    TArray<uint32> Offsets;          // neuron i's connections are Offsets[i] .. Offsets[i + 1] - 1
    TArray<int32> Targets;           // who each connection goes to
    TArray<float> Push;              // how hard each connection pushes (synapse count x mV per synapse, signed)
    TArray<int32> LoomSlots[2];      // looming detectors (LC4 + LPLC2), left and right
    TArray<int8> GiantFiberSide;     // per neuron: 0 = left giant fiber, 1 = right, -1 = neither
    TArray<uint8> IsLoom;            // per neuron: 1 = a looming detector (either side)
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

    // the current looming poke
    EFlyBrainSide PokeSide = EFlyBrainSide::Left;
    float PokeChancePerStep = 0.f;   // each looming neuron's chance to get an input spike this step
    int32 PokeStepsLeft = 0;

    int32 GiantFiberSpikes[2] = { 0, 0 };
    int32 LoomSpikes = 0;            // looming detector spikes (both sides), for the brain picture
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

    /** fresh brain at rest, then looming on Side at RateHz for PokeMs. keeps thinking for RunMs, then goes idle */
    void StartLooming(EFlyBrainSide Side, float RateHz, float PokeMs, float RunMs);

    /** stop thinking now (go idle) */
    void Stop();

    /** still thinking */
    bool IsRunning() const { return RunStepsLeft > 0; }

    /** giant fiber (escape neuron) spikes on Side since the last StartLooming */
    int32 GetGiantFiberSpikes(EFlyBrainSide Side) const;

    /** looming detector spikes (both sides) since the last StartLooming */
    int32 GetLoomSpikes() const { return State.LoomSpikes; }

    /** runs Ms of brain time right now instead of spread over frames (for the test command) */
    void RunNow(float Ms);
};
