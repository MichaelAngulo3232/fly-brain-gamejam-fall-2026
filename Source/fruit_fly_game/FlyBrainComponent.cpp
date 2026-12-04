// FlyBrainComponent.cpp

#include "FlyBrainComponent.h"
#include "FlyNeuronIDs.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "fruit_fly_game.h"

// ---- BRAIN CORE START (plain C++, also compiled by the standalone test) ----
namespace
{
    // same settings as tools/brainsim.py (millivolts / milliseconds). change them there and here together
    constexpr float BrainVRest = -52.f;
    constexpr float BrainVThresh = -45.f;
    constexpr float BrainVReset = -52.f;
    constexpr float BrainTauMembrane = 20.f;
    constexpr float BrainTauSynapse = 5.f;
    constexpr float BrainRefractoryMs = 2.2f;
    constexpr float BrainMvPerSynapse = 0.275f;
    constexpr float BrainInputKick = BrainMvPerSynapse * 250.f;   // how hard one game input spike pushes
    constexpr float BrainAmmoUsedPerSpike = 0.5f;
    constexpr float BrainAmmoRefillMs = 300.f;
    constexpr float BrainDtMs = 0.1f;                              // one step
    constexpr int32 BrainDelaySteps = 18;                          // DELAY 1.8 ms / DT 0.1 ms

    /** reads a little-endian value at Offset, false if the file is too short */
    template <typename T>
    bool BrainRead(const TArray<uint8>& Bytes, int64& Offset, T& Out)
    {
        if (Offset + (int64)sizeof(T) > (int64)Bytes.Num())
        {
            return false;
        }
        FMemory::Memcpy(&Out, Bytes.GetData() + Offset, sizeof(T));
        Offset += sizeof(T);
        return true;
    }

    /** FlyWire IDs of the groups -> slots in this brain (IDs it doesn't have are skipped) */
    TArray<int32> BrainSlotsOf(const TMap<int64, int32>& SlotOf, const TArray<int64>& GroupA, const TArray<int64>& GroupB)
    {
        TArray<int32> Slots;
        for (const TArray<int64>* Group : { &GroupA, &GroupB })
        {
            for (const int64 Id : *Group)
            {
                if (const int32* Slot = SlotOf.Find(Id))
                {
                    Slots.Add(*Slot);
                }
            }
        }
        return Slots;
    }

    /** a .bin brain (layout in tools/brainsim.py, load_brain) -> wiring. false if the file is broken */
    bool BrainParse(const TArray<uint8>& Bytes, FFlyBrainWiring& Out)
    {
        if (Bytes.Num() < 16 || FMemory::Memcmp(Bytes.GetData(), "FLYB", 4) != 0)
        {
            return false;
        }
        int64 Offset = 4;
        uint32 Version = 0, N = 0, E = 0;
        if (!BrainRead(Bytes, Offset, Version) || !BrainRead(Bytes, Offset, N) || !BrainRead(Bytes, Offset, E))
        {
            return false;
        }
        const int64 Needed = 16 + 8 * (int64)N + 12 * (int64)N + (int64)N + 4 * ((int64)N + 1) + 4 * (int64)E + 2 * (int64)E;
        if (N == 0 || (int64)Bytes.Num() < Needed)
        {
            return false;
        }

        Offset = 16;
        const int32 Count = (int32)N;
        const int32 Connections = (int32)E;
        TMap<int64, int32> SlotOf;
        SlotOf.Reserve(Count);
        for (int32 i = 0; i < Count; ++i)
        {
            int64 Id = 0;
            BrainRead(Bytes, Offset, Id);
            SlotOf.Add(Id, i);
        }
        Offset += 12 * (int64)Count;   // positions: only the brain view pictures use them
        Offset += (int64)Count;        // flags: only the Python checks use them

        Out.NumNeurons = Count;
        Out.Offsets.SetNumUninitialized(Count + 1);
        for (int32 i = 0; i <= Count; ++i)
        {
            BrainRead(Bytes, Offset, Out.Offsets[i]);
            if (Out.Offsets[i] > E || (i > 0 && Out.Offsets[i] < Out.Offsets[i - 1]))
            {
                return false;
            }
        }
        Out.Targets.SetNumUninitialized(Connections);
        for (int32 i = 0; i < Connections; ++i)
        {
            uint32 Target = 0;
            BrainRead(Bytes, Offset, Target);
            if (Target >= N)
            {
                return false;
            }
            Out.Targets[i] = (int32)Target;
        }
        Out.Push.SetNumUninitialized(Connections);
        for (int32 i = 0; i < Connections; ++i)
        {
            int16 Weight = 0;
            BrainRead(Bytes, Offset, Weight);
            Out.Push[i] = BrainMvPerSynapse * (float)Weight;
        }

        const TArray<int64> None;
        Out.InputSlots[(int32)EFlyBrainSense::Looming][0] = BrainSlotsOf(SlotOf, FlyNeurons::LOOM_LC4_LEFT, FlyNeurons::LOOM_LPLC2_LEFT);
        Out.InputSlots[(int32)EFlyBrainSense::Looming][1] = BrainSlotsOf(SlotOf, FlyNeurons::LOOM_LC4_RIGHT, FlyNeurons::LOOM_LPLC2_RIGHT);
        Out.InputSlots[(int32)EFlyBrainSense::Smell][0] = BrainSlotsOf(SlotOf, FlyNeurons::SMELL_FRUIT_LEFT, None);
        Out.InputSlots[(int32)EFlyBrainSense::Smell][1] = BrainSlotsOf(SlotOf, FlyNeurons::SMELL_FRUIT_RIGHT, None);

        Out.IsLoom.Init(0, Count);
        Out.IsSmell.Init(0, Count);
        for (int32 Side = 0; Side < 2; ++Side)
        {
            for (const int32 Slot : Out.InputSlots[(int32)EFlyBrainSense::Looming][Side])
            {
                Out.IsLoom[Slot] = 1;
            }
            for (const int32 Slot : Out.InputSlots[(int32)EFlyBrainSense::Smell][Side])
            {
                Out.IsSmell[Slot] = 1;
            }
        }

        Out.GiantFiberSide.Init(-1, Count);
        Out.ChaseSide.Init(-1, Count);
        const TArray<int64>* GiantFibers[2] = { &FlyNeurons::GIANT_FIBER_LEFT, &FlyNeurons::GIANT_FIBER_RIGHT };
        const TArray<int64>* Chasers[2] = { &FlyNeurons::CHASE_LEFT, &FlyNeurons::CHASE_RIGHT };
        for (int32 Side = 0; Side < 2; ++Side)
        {
            for (const int32 Slot : BrainSlotsOf(SlotOf, *GiantFibers[Side], None))
            {
                Out.GiantFiberSide[Slot] = (int8)Side;
            }
            for (const int32 Slot : BrainSlotsOf(SlotOf, *Chasers[Side], None))
            {
                Out.ChaseSide[Slot] = (int8)Side;
            }
        }
        return true;
    }

    /** every neuron back to rest, counts cleared */
    void BrainReset(const FFlyBrainWiring& W, FFlyBrainState& S)
    {
        const int32 N = W.NumNeurons;
        S.Voltage.Init(BrainVRest, N);
        S.Synaptic.Init(0.f, N);
        S.Refractory.Init(0.f, N);
        S.Ammo.Init(1.f, N);
        S.LastSpikeMs.Init(-1.0e9f, N);
        S.Travelling.Init(0.f, N * BrainDelaySteps);
        S.StepCount = 0;
        S.PokeStepsLeft = 0;
        S.GiantFiberSpikes[0] = 0;
        S.GiantFiberSpikes[1] = 0;
        S.ChaseSpikes[0] = 0;
        S.ChaseSpikes[1] = 0;
        S.LoomSpikes = 0;
        S.SmellSpikes = 0;
    }

    /** one 0.1 ms step: the loop body of simulate() in tools/brainsim.py */
    void BrainStep(const FFlyBrainWiring& W, FFlyBrainState& S, FRandomStream& Random)
    {
        const int32 N = W.NumNeurons;
        const float NowMs = (float)((double)S.StepCount * BrainDtMs);

        // spikes sent 1.8 ms ago arrive now. this row then collects this step's spikes, which arrive 1.8 ms later
        float* Row = S.Travelling.GetData() + (int64)(S.StepCount % BrainDelaySteps) * N;
        float* Synaptic = S.Synaptic.GetData();
        for (int32 i = 0; i < N; ++i)
        {
            Synaptic[i] += Row[i];
            Row[i] = 0.f;
        }

        // game input: random spikes into the poked sense's neurons, each side at its own rate
        if (S.PokeStepsLeft > 0)
        {
            for (int32 Side = 0; Side < 2; ++Side)
            {
                const float Chance = S.PokeChancePerStep[Side];
                if (Chance <= 0.f)
                {
                    continue;
                }
                for (const int32 Slot : W.InputSlots[(int32)S.PokeSense][Side])
                {
                    if (Random.FRand() < Chance)
                    {
                        Synaptic[Slot] += BrainInputKick;
                    }
                }
            }
            --S.PokeStepsLeft;
        }

        float* Voltage = S.Voltage.GetData();
        float* Refractory = S.Refractory.GetData();
        float* Ammo = S.Ammo.GetData();
        float* LastSpikeMs = S.LastSpikeMs.GetData();
        const uint32* Offsets = W.Offsets.GetData();
        const int32* Targets = W.Targets.GetData();
        const float* Push = W.Push.GetData();
        const int8* GiantFiberSide = W.GiantFiberSide.GetData();
        const int8* ChaseSide = W.ChaseSide.GetData();
        const uint8* IsLoom = W.IsLoom.GetData();
        const uint8* IsSmell = W.IsSmell.GetData();
        for (int32 i = 0; i < N; ++i)
        {
            if (Refractory[i] <= 0.f)
            {
                Voltage[i] += BrainDtMs * (BrainVRest - Voltage[i] + Synaptic[i]) / BrainTauMembrane;
            }
            Synaptic[i] -= BrainDtMs * Synaptic[i] / BrainTauSynapse;
            Refractory[i] -= BrainDtMs;

            if (Voltage[i] > BrainVThresh)
            {
                Voltage[i] = BrainVReset;
                Refractory[i] = BrainRefractoryMs;

                // ammo: refill since the last spike, fire at that strength, then use some up
                const float Strength = 1.f - (1.f - Ammo[i]) * FMath::Exp(-(NowMs - LastSpikeMs[i]) / BrainAmmoRefillMs);
                Ammo[i] = Strength * (1.f - BrainAmmoUsedPerSpike);
                LastSpikeMs[i] = NowMs;

                if (GiantFiberSide[i] >= 0)
                {
                    ++S.GiantFiberSpikes[GiantFiberSide[i]];
                }
                if (ChaseSide[i] >= 0)
                {
                    ++S.ChaseSpikes[ChaseSide[i]];
                }
                S.LoomSpikes += IsLoom[i];
                S.SmellSpikes += IsSmell[i];

                // send it down every connection
                const int32 Last = (int32)Offsets[i + 1];
                for (int32 c = (int32)Offsets[i]; c < Last; ++c)
                {
                    Row[Targets[c]] += Push[c] * Strength;
                }
            }
        }
        ++S.StepCount;
    }
}
// ---- BRAIN CORE END ----

namespace
{
    /** loaded brain files, shared by every fly (each file is read from disk once) */
    TMap<FString, TWeakPtr<const FFlyBrainWiring>> BrainLoadedFiles;

    /** Fly.TestDodgerBrain: the check_brain.py looming test, in Unreal */
    void BrainRunTest()
    {
        UFlyBrainComponent* TestBrain = NewObject<UFlyBrainComponent>(GetTransientPackage());
        if (!TestBrain->LoadBrain(TEXT("dodger.bin")))
        {
            UE_LOG(Logfruit_fly_game, Error, TEXT("Fly.TestDodgerBrain: couldn't load Content/Brains/dodger.bin"));
            return;
        }
        for (const EFlyBrainSide Side : { EFlyBrainSide::Left, EFlyBrainSide::Right })
        {
            TestBrain->StartLooming(Side, 100.f, 800.f, 800.f);   // strong looming for 800 ms
            TestBrain->RunNow(800.f);
            UE_LOG(Logfruit_fly_game, Display, TEXT("Fly.TestDodgerBrain: looming from the %s -> giant fiber left %d, right %d (Python: about 73 on that side, 0 on the other)"),
                Side == EFlyBrainSide::Left ? TEXT("LEFT") : TEXT("RIGHT"),
                TestBrain->GetGiantFiberSpikes(EFlyBrainSide::Left), TestBrain->GetGiantFiberSpikes(EFlyBrainSide::Right));
        }
    }

    /** Fly.TestSnifferBrain: smell into sniffer.bin, the way a sniff does it */
    void BrainRunSnifferTest()
    {
        UFlyBrainComponent* TestBrain = NewObject<UFlyBrainComponent>(GetTransientPackage());
        if (!TestBrain->LoadBrain(TEXT("sniffer.bin")))
        {
            UE_LOG(Logfruit_fly_game, Error, TEXT("Fly.TestSnifferBrain: couldn't load Content/Brains/sniffer.bin"));
            return;
        }
        for (const float RateHz : { 0.25f, 0.5f, 1.f })
        {
            int32 Attacks = 0;
            for (int32 Sniff = 0; Sniff < 20; ++Sniff)
            {
                TestBrain->StartPoke(EFlyBrainSense::Smell, RateHz, RateHz, 100.f, 200.f);
                TestBrain->RunNow(200.f);
                Attacks += (TestBrain->GetChaseSpikes(EFlyBrainSide::Left) + TestBrain->GetChaseSpikes(EFlyBrainSide::Right)) > 0 ? 1 : 0;
            }
            UE_LOG(Logfruit_fly_game, Display, TEXT("Fly.TestSnifferBrain: smell %.2f Hz -> chase neurons fired on %d of 20 sniffs (C++ test outside Unreal: about 3, 12, 19)"),
                RateHz, Attacks);
        }
    }

    FAutoConsoleCommand BrainSnifferTestCommand(
        TEXT("Fly.TestSnifferBrain"),
        TEXT("Sniffs into sniffer.bin at three smell strengths and logs how often the chase neurons fire."),
        FConsoleCommandDelegate::CreateStatic(&BrainRunSnifferTest));

    FAutoConsoleCommand BrainTestCommand(
        TEXT("Fly.TestDodgerBrain"),
        TEXT("Runs strong looming into dodger.bin from each side and logs the giant fiber (escape) spikes."),
        FConsoleCommandDelegate::CreateStatic(&BrainRunTest));
}

UFlyBrainComponent::UFlyBrainComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    Random.GenerateNewSeed();
}

bool UFlyBrainComponent::LoadBrain(const FString& FileName)
{
    if (const TWeakPtr<const FFlyBrainWiring>* Cached = BrainLoadedFiles.Find(FileName))
    {
        Wiring = Cached->Pin();
        if (Wiring.IsValid())
        {
            return true;
        }
    }

    const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Brains"), FileName);
    TArray<uint8> Bytes;
    TSharedPtr<FFlyBrainWiring> Loaded = MakeShared<FFlyBrainWiring>();
    if (!FFileHelper::LoadFileToArray(Bytes, *Path) || !BrainParse(Bytes, *Loaded))
    {
        UE_LOG(Logfruit_fly_game, Warning, TEXT("FlyBrain: couldn't load %s, flies using it fall back to a coin flip"), *Path);
        Wiring.Reset();
        return false;
    }

    Wiring = Loaded;
    BrainLoadedFiles.Add(FileName, Wiring);
    UE_LOG(Logfruit_fly_game, Log, TEXT("FlyBrain: loaded %s (%d neurons)"), *FileName, Loaded->NumNeurons);
    return true;
}

void UFlyBrainComponent::StartPoke(EFlyBrainSense Sense, float LeftHz, float RightHz, float PokeMs, float RunMs)
{
    if (!Wiring.IsValid())
    {
        return;
    }
    BrainReset(*Wiring, State);
    State.PokeSense = Sense;
    State.PokeChancePerStep[0] = FMath::Max(LeftHz, 0.f) * BrainDtMs / 1000.f;
    State.PokeChancePerStep[1] = FMath::Max(RightHz, 0.f) * BrainDtMs / 1000.f;
    State.PokeStepsLeft = FMath::Max(FMath::RoundToInt(PokeMs / BrainDtMs), 0);
    RunStepsLeft = FMath::Max(FMath::RoundToInt(RunMs / BrainDtMs), 0);
    LeftoverMs = 0.0;
}

void UFlyBrainComponent::StartLooming(EFlyBrainSide Side, float RateHz, float PokeMs, float RunMs)
{
    const bool bLeft = Side == EFlyBrainSide::Left;
    StartPoke(EFlyBrainSense::Looming, bLeft ? RateHz : 0.f, bLeft ? 0.f : RateHz, PokeMs, RunMs);
}

bool UFlyBrainComponent::CanSense(EFlyBrainSense Sense) const
{
    return Wiring.IsValid()
        && Wiring->InputSlots[(int32)Sense][0].Num() > 0
        && Wiring->InputSlots[(int32)Sense][1].Num() > 0;
}

void UFlyBrainComponent::Stop()
{
    RunStepsLeft = 0;
    LeftoverMs = 0.0;
}

int32 UFlyBrainComponent::GetGiantFiberSpikes(EFlyBrainSide Side) const
{
    return State.GiantFiberSpikes[(int32)Side];
}

int32 UFlyBrainComponent::GetChaseSpikes(EFlyBrainSide Side) const
{
    return State.ChaseSpikes[(int32)Side];
}

void UFlyBrainComponent::RunNow(float Ms)
{
    if (!Wiring.IsValid())
    {
        return;
    }
    const int32 Steps = FMath::Min(FMath::RoundToInt(Ms / BrainDtMs), RunStepsLeft);
    for (int32 i = 0; i < Steps; ++i)
    {
        BrainStep(*Wiring, State, Random);
    }
    RunStepsLeft -= Steps;
}

void UFlyBrainComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (RunStepsLeft <= 0 || !Wiring.IsValid())
    {
        return;   // idle: no brain work
    }

    // the brain runs in real time: this frame's worth of steps (capped, so one long frame can't cause a hitch)
    LeftoverMs += FMath::Min((double)DeltaTime * 1000.0, 50.0);
    const int32 Steps = FMath::Min((int32)(LeftoverMs / BrainDtMs), RunStepsLeft);
    LeftoverMs -= Steps * (double)BrainDtMs;
    for (int32 i = 0; i < Steps; ++i)
    {
        BrainStep(*Wiring, State, Random);
    }
    RunStepsLeft -= Steps;
}
