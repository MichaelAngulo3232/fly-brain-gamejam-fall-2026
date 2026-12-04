// FlyBrainComponent: one fly's neurons. Loads a brain file from Content/Brains (made by tools/build_brains.py)
// and runs it with exactly the same math as tools/brainsim.py, so what the Python checks test is what the game runs.
// Two ways to run:
//   pokes (dodger, sniffer): on the game thread, only while a decision is going. idle flies do no brain work
//   living (the boss): StartLiving gives the brain its own thread and it runs nonstop in real time. it only works on
//     neurons that are doing something (same math, settled neurons are skipped), and it can be damaged
// Console commands to check it in Unreal: Fly.TestDodgerBrain, Fly.TestSnifferBrain, Fly.TestBossBrain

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
    TArray<int8> SteerSide;          // per neuron: 0 = left steering neuron (DNa01, DNa02), 1 = right, -1 = neither
    TArray<uint8> IsMovement;        // per neuron: 1 = a descending (movement output) neuron, from the file's flags

    // where each neuron is, seen from the front like the HUD brain picture (FlyWire micrometers: x = left to right,
    // the fly's left at small x, y = top to bottom). only brain damage and the live picture use these
    TArray<float> FrontX;
    TArray<float> FrontY;
    TArray<uint8> HasPosition;       // 0 = the file has no spot for this neuron
    TArray<int32> Cell;              // its dot in the live picture (y * PictureWidth + x), -1 = none
    float MinX = 0.f, MaxX = 0.f, MinY = 0.f, MaxY = 0.f;   // the brain's size, front view
    int32 CellCount = 0;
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

/** one spike on its way down a connection: lands on Target 1.8 ms after it was sent */
struct FFlyBrainEvent
{
    int32 Target = 0;
    float Push = 0.f;
};

/** a brain that runs nonstop (the boss): only neurons that are doing something get worked on, and it can be damaged.
 *  same neuron math as FFlyBrainState; a neuron that has settled back to rest is skipped until a spike reaches it */
struct FFlyLiveBrain
{
    TArray<float> Voltage;
    TArray<float> Synaptic;
    TArray<float> Refractory;
    TArray<float> Ammo;
    TArray<float> LastSpikeMs;
    TArray<uint8> Awake;                     // 1 = in AwakeList (not settled at rest)
    TArray<uint8> Dead;                      // 1 = killed by brain damage: never fires again
    TArray<int32> AwakeList;                 // the neurons worked on this step
    TArray<int32> StillAwake;                // scratch for the next AwakeList
    TArray<TArray<FFlyBrainEvent>> OnTheWay; // [step % delay]: spikes landing on that step
    int64 StepCount = 0;
    int32 AliveNeurons = 0;

    // what the senses feed in: [sense][side] chance per step that each input neuron gets a spike
    float SteadyChance[2][2] = { { 0.f, 0.f }, { 0.f, 0.f } };   // ongoing (smell)
    float BurstChance[2][2] = { { 0.f, 0.f }, { 0.f, 0.f } };    // short bursts (a swing's looming)
    int32 BurstStepsLeft[2] = { 0, 0 };

    // what came out, counted since the start (never reset, so readers take differences)
    int64 GiantFiberSpikes[2] = { 0, 0 };
    int64 ChaseSpikes[2] = { 0, 0 };
    int64 SteerSpikes[2] = { 0, 0 };
    int64 LoomSpikes = 0;
    int64 SmellSpikes = 0;
    int64 TotalSpikes = 0;

    // for the live picture: spikes per picture cell since the last picture
    TArray<uint16> CellSpikes;
};

// ---- BRAIN CORE TYPES END ----

class FFlyLiveBrainRunner;
class UTexture2D;

/** what a living brain has done, counted since it started (a copy from its thread) */
struct FFlyBrainLiveReport
{
    int64 GiantFiberSpikes[2] = { 0, 0 };
    int64 ChaseSpikes[2] = { 0, 0 };
    int64 LoomSpikes = 0;
    int64 SmellSpikes = 0;
    int64 TotalSpikes = 0;
    int32 AliveNeurons = 0;
    float AliveLeft = 1.f;           // share of the left half's neurons still alive
    float AliveRight = 1.f;          // same, right half
    float AliveMovement = 1.f;       // share of the movement (descending) neurons still alive
    double BrainMs = 0.0;            // brain time run so far
    float SpeedVsRealTime = 0.f;     // how fast its thread runs it: 2 = twice as fast as real time needs
};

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

    // ---- living mode (the boss) ----

    /** the brain's own thread, while living */
    TSharedPtr<FFlyLiveBrainRunner> Runner;

    /** the latest counts from the brain's thread */
    FFlyBrainLiveReport LastReport;

    /** counts when the current poke started: while living, the getters count from here, like after a normal poke */
    FFlyBrainLiveReport PokeStart;

    /** brain time the current poke's decision window ends */
    double PokeWindowEndMs = 0.0;

    /** the thread's speed has been logged once */
    bool bSpeedLogged = false;

    /** every neuron as a dot that lights up when it fires, damage drawn as lesions. same layout as the HUD brain picture */
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> LivePicture;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void BeginDestroy() override;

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

    /** still thinking (living: the current poke's decision window is still open) */
    bool IsRunning() const;

    /** giant fiber (escape neuron) spikes on Side since the last poke */
    int32 GetGiantFiberSpikes(EFlyBrainSide Side) const;

    /** chase neuron spikes on Side since the last poke */
    int32 GetChaseSpikes(EFlyBrainSide Side) const;

    /** looming detector spikes (both sides) since the last poke */
    int32 GetLoomSpikes() const;

    /** smell neuron spikes (both sides) since the last poke */
    int32 GetSmellSpikes() const;

    /** runs Ms of brain time right now instead of spread over frames (for the test command) */
    void RunNow(float Ms);

    // ---- living mode (the boss) ----

    /** gives the loaded brain its own thread: from now on it runs nonstop in real time, fed by SetSteadySense and the pokes.
     *  StartPoke / StartLooming still work: they add a burst of input and the getters count from that moment */
    bool StartLiving();

    /** stops the brain's thread (it dies with the fly) */
    void StopLiving();

    /** running on its own thread */
    bool IsLiving() const { return Runner.IsValid(); }

    /** ongoing input while living, e.g. the banana's smell at each antenna (spikes per second per input neuron, 0 = off) */
    void SetSteadySense(EFlyBrainSense Sense, float LeftHz, float RightHz);

    /** brain damage while living: kills every neuron within RadiusUm (micrometers, front view) of a spot.
     *  AcrossX / AcrossY: where on the brain, -1 to 1 (x -1 = the fly's left side, y -1 = the top) */
    void DamageBrain(float AcrossX, float AcrossY, float RadiusUm);

    /** the latest counts from the living brain (all zero when not living) */
    const FFlyBrainLiveReport& GetLiveReport() const { return LastReport; }

    /** neurons still alive (all of them unless it's living and damaged) */
    int32 GetAliveNeuronCount() const;

    /** the live picture while living (and frozen after it died), else null */
    UTexture2D* GetLivePicture() const;
};
