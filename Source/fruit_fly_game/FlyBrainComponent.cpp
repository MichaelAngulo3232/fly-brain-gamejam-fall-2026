// FlyBrainComponent.cpp

#include "FlyBrainComponent.h"
#include "FlyNeuronIDs.h"
#include "Engine/Texture2D.h"
#include "RHITypes.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "UObject/Package.h"
#include "fruit_fly_game.h"
#include <atomic>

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

    // the live picture: same dot grid as tools/build_brain_view_art.py (each dot = 2 x 2 pixels of T_BrainBase),
    // so a neuron's dot lands right on top of its dim dot in Beth's picture
    constexpr int32 BrainPictureWidth = 320;
    constexpr int32 BrainPictureHeight = 170;
    constexpr int32 BrainPicturePad = 10;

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

        // positions, front view (x, y). z (front to back) isn't needed: damage and the picture both look from the front
        Out.FrontX.SetNumUninitialized(Count);
        Out.FrontY.SetNumUninitialized(Count);
        Out.HasPosition.Init(0, Count);
        bool bAnyPosition = false;
        for (int32 i = 0; i < Count; ++i)
        {
            float X = 0.f, Y = 0.f, Z = 0.f;
            BrainRead(Bytes, Offset, X);
            BrainRead(Bytes, Offset, Y);
            BrainRead(Bytes, Offset, Z);
            Out.FrontX[i] = X;
            Out.FrontY[i] = Y;
            if (FMath::Abs(X) + FMath::Abs(Y) + FMath::Abs(Z) > 0.f)
            {
                Out.HasPosition[i] = 1;
                Out.MinX = bAnyPosition ? FMath::Min(Out.MinX, X) : X;
                Out.MaxX = bAnyPosition ? FMath::Max(Out.MaxX, X) : X;
                Out.MinY = bAnyPosition ? FMath::Min(Out.MinY, Y) : Y;
                Out.MaxY = bAnyPosition ? FMath::Max(Out.MaxY, Y) : Y;
                bAnyPosition = true;
            }
        }
        Out.IsMovement.Init(0, Count);   // flags: bit 0 = descending (movement output) neuron
        for (int32 i = 0; i < Count; ++i)
        {
            uint8 Flags = 0;
            BrainRead(Bytes, Offset, Flags);
            Out.IsMovement[i] = Flags & 1;
        }

        // each neuron's dot in the live picture: the brain fitted into the grid, centered (build_brain_view_art.py)
        Out.CellCount = BrainPictureWidth * BrainPictureHeight;
        Out.Cell.Init(-1, Count);
        if (bAnyPosition && Out.MaxX > Out.MinX && Out.MaxY > Out.MinY)
        {
            const float Scale = FMath::Min((BrainPictureWidth - 2 * BrainPicturePad) / (Out.MaxX - Out.MinX),
                                           (BrainPictureHeight - 2 * BrainPicturePad) / (Out.MaxY - Out.MinY));
            const float OffX = (BrainPictureWidth - (Out.MaxX - Out.MinX) * Scale) / 2.f;
            const float OffY = (BrainPictureHeight - (Out.MaxY - Out.MinY) * Scale) / 2.f;
            for (int32 i = 0; i < Count; ++i)
            {
                if (Out.HasPosition[i])
                {
                    const int32 PX = FMath::Clamp((int32)((Out.FrontX[i] - Out.MinX) * Scale + OffX), 0, BrainPictureWidth - 1);
                    const int32 PY = FMath::Clamp((int32)((Out.FrontY[i] - Out.MinY) * Scale + OffY), 0, BrainPictureHeight - 1);
                    Out.Cell[i] = PY * BrainPictureWidth + PX;
                }
            }
        }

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
        Out.SteerSide.Init(-1, Count);
        const TArray<int64>* GiantFibers[2] = { &FlyNeurons::GIANT_FIBER_LEFT, &FlyNeurons::GIANT_FIBER_RIGHT };
        const TArray<int64>* Chasers[2] = { &FlyNeurons::CHASE_LEFT, &FlyNeurons::CHASE_RIGHT };
        const TArray<int64>* SteerA[2] = { &FlyNeurons::STEER_A_LEFT, &FlyNeurons::STEER_A_RIGHT };
        const TArray<int64>* SteerB[2] = { &FlyNeurons::STEER_B_LEFT, &FlyNeurons::STEER_B_RIGHT };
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
            for (const int32 Slot : BrainSlotsOf(SlotOf, *SteerA[Side], *SteerB[Side]))
            {
                Out.SteerSide[Slot] = (int8)Side;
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

    /** the live brain at rest, nothing on the way, every neuron alive */
    void LiveBrainReset(const FFlyBrainWiring& W, FFlyLiveBrain& L)
    {
        const int32 N = W.NumNeurons;
        L.Voltage.Init(BrainVRest, N);
        L.Synaptic.Init(0.f, N);
        L.Refractory.Init(0.f, N);
        L.Ammo.Init(1.f, N);
        L.LastSpikeMs.Init(-1.0e9f, N);
        L.Awake.Init(0, N);
        L.Dead.Init(0, N);
        L.AwakeList.Reset();
        L.StillAwake.Reset();
        L.OnTheWay.SetNum(BrainDelaySteps);
        for (TArray<FFlyBrainEvent>& Slot : L.OnTheWay)
        {
            Slot.Reset();
        }
        L.StepCount = 0;
        L.AliveNeurons = N;
        L.CellSpikes.Init(0, W.CellCount);
    }

    /** puts a neuron on the work list (it got input) */
    inline void LiveBrainWake(FFlyLiveBrain& L, int32 i)
    {
        if (!L.Awake[i])
        {
            L.Awake[i] = 1;
            L.AwakeList.Add(i);
        }
    }

    /** kills the neurons in a patch around (X, Y), front view, about RadiusUm across. the patch has a torn, uneven edge
     *  (its radius wobbles around the outline) like real tissue damage, not a clean circle. returns how many died */
    int32 LiveBrainDamage(const FFlyBrainWiring& W, FFlyLiveBrain& L, float X, float Y, float RadiusUm, FRandomStream& Random)
    {
        // centered on the living neuron nearest the aimed spot, so a hit always lands on brain, not on the gaps
        float Nearest = 1.0e30f;
        float CenterX = X, CenterY = Y;
        for (int32 i = 0; i < W.NumNeurons; ++i)
        {
            if (L.Dead[i] || !W.HasPosition[i])
            {
                continue;
            }
            const float D = (W.FrontX[i] - X) * (W.FrontX[i] - X) + (W.FrontY[i] - Y) * (W.FrontY[i] - Y);
            if (D < Nearest)
            {
                Nearest = D;
                CenterX = W.FrontX[i];
                CenterY = W.FrontY[i];
            }
        }
        X = CenterX;
        Y = CenterY;

        // the edge: two slow wobbles around the outline, plus a little roughness per neuron
        const float PhaseA = Random.FRandRange(0.f, 6.2832f);
        const float PhaseB = Random.FRandRange(0.f, 6.2832f);
        const float Stretch = Random.FRandRange(0.8f, 1.25f);   // a bit longer one way than the other
        int32 Killed = 0;
        for (int32 i = 0; i < W.NumNeurons; ++i)
        {
            if (L.Dead[i] || !W.HasPosition[i])
            {
                continue;
            }
            const float DX = W.FrontX[i] - X;
            const float DY = W.FrontY[i] - Y;
            const float Reach = 1.6f * RadiusUm;
            if (DX * DX + DY * DY > Reach * Reach)
            {
                continue;
            }
            const float Angle = FMath::Atan2(DY, DX);
            const float Edge = RadiusUm * (1.f + 0.22f * FMath::Sin(3.f * Angle + PhaseA) + 0.12f * FMath::Sin(5.f * Angle + PhaseB))
                * Random.FRandRange(0.92f, 1.08f);
            const float SX = DX * Stretch;
            const float SY = DY / Stretch;
            if (SX * SX + SY * SY <= Edge * Edge)
            {
                L.Dead[i] = 1;
                L.Voltage[i] = BrainVRest;
                L.Synaptic[i] = 0.f;
                ++Killed;
            }
        }
        L.AliveNeurons -= Killed;
        return Killed;
    }

    /** one 0.1 ms step of the live brain. same math as BrainStep, but only for neurons that aren't settled at rest */
    void LiveBrainStep(const FFlyBrainWiring& W, FFlyLiveBrain& L, FRandomStream& Random)
    {
        // a neuron this close to rest, with this little input left, counts as settled (0.01 mV: threshold is 7 mV away)
        constexpr float SettledVolts = 0.01f;
        constexpr float SettledInput = 0.001f;

        const float NowMs = (float)((double)L.StepCount * BrainDtMs);
        TArray<FFlyBrainEvent>& Landing = L.OnTheWay[(int32)(L.StepCount % BrainDelaySteps)];
        uint8* Dead = L.Dead.GetData();
        float* Synaptic = L.Synaptic.GetData();

        // spikes sent 1.8 ms ago land now. this slot then collects this step's spikes
        for (const FFlyBrainEvent& Event : Landing)
        {
            if (!Dead[Event.Target])
            {
                Synaptic[Event.Target] += Event.Push;
                LiveBrainWake(L, Event.Target);
            }
        }
        Landing.Reset();

        // the senses: random spikes into the input neurons, ongoing + bursts
        for (int32 Sense = 0; Sense < 2; ++Sense)
        {
            const bool bBurst = L.BurstStepsLeft[Sense] > 0;
            for (int32 Side = 0; Side < 2; ++Side)
            {
                const float Chance = L.SteadyChance[Sense][Side] + (bBurst ? L.BurstChance[Sense][Side] : 0.f);
                if (Chance <= 0.f)
                {
                    continue;
                }
                for (const int32 Slot : W.InputSlots[Sense][Side])
                {
                    if (Random.FRand() < Chance && !Dead[Slot])
                    {
                        Synaptic[Slot] += BrainInputKick;
                        LiveBrainWake(L, Slot);
                    }
                }
            }
            if (bBurst)
            {
                --L.BurstStepsLeft[Sense];
            }
        }

        float* Voltage = L.Voltage.GetData();
        float* Refractory = L.Refractory.GetData();
        float* Ammo = L.Ammo.GetData();
        float* LastSpikeMs = L.LastSpikeMs.GetData();
        const uint32* Offsets = W.Offsets.GetData();
        const int32* Targets = W.Targets.GetData();
        const float* Push = W.Push.GetData();
        L.StillAwake.Reset();
        for (const int32 i : L.AwakeList)
        {
            if (Dead[i])
            {
                L.Awake[i] = 0;
                continue;
            }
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

                const float Strength = 1.f - (1.f - Ammo[i]) * FMath::Exp(-(NowMs - LastSpikeMs[i]) / BrainAmmoRefillMs);
                Ammo[i] = Strength * (1.f - BrainAmmoUsedPerSpike);
                LastSpikeMs[i] = NowMs;

                ++L.TotalSpikes;
                if (W.GiantFiberSide[i] >= 0)
                {
                    ++L.GiantFiberSpikes[W.GiantFiberSide[i]];
                }
                if (W.ChaseSide[i] >= 0)
                {
                    ++L.ChaseSpikes[W.ChaseSide[i]];
                }
                if (W.SteerSide[i] >= 0)
                {
                    ++L.SteerSpikes[W.SteerSide[i]];
                }
                L.LoomSpikes += W.IsLoom[i];
                L.SmellSpikes += W.IsSmell[i];
                if (W.Cell[i] >= 0 && L.CellSpikes[W.Cell[i]] < 0xFFFF)
                {
                    ++L.CellSpikes[W.Cell[i]];
                }

                const int32 Last = (int32)Offsets[i + 1];
                for (int32 c = (int32)Offsets[i]; c < Last; ++c)
                {
                    Landing.Add(FFlyBrainEvent{ Targets[c], Push[c] * Strength });
                }
                L.StillAwake.Add(i);   // still recovering from the spike
            }
            else if (Refractory[i] > 0.f
                || FMath::Abs(Voltage[i] - BrainVRest) > SettledVolts
                || FMath::Abs(Synaptic[i]) > SettledInput)
            {
                L.StillAwake.Add(i);
            }
            else
            {
                Voltage[i] = BrainVRest;   // settled: back to exactly rest, skipped until a spike reaches it
                Synaptic[i] = 0.f;
                L.Awake[i] = 0;
            }
        }
        Swap(L.AwakeList, L.StillAwake);
        ++L.StepCount;
    }
}
// ---- BRAIN CORE END ----

// ---- LIVE RUNNER START (the living brain's thread, the boss. also compiled by the standalone test) ----

/** runs one FFlyLiveBrain on its own thread, in real time. the game thread only talks to it through the calls below */
class FFlyLiveBrainRunner : public FRunnable
{
public:
    FFlyLiveBrainRunner(const TSharedPtr<const FFlyBrainWiring>& InWiring, int32 Seed)
        : Wiring(InWiring), Random(Seed)
    {
        const FFlyBrainWiring& W = *Wiring;
        LiveBrainReset(W, Brain);

        // per picture dot: how many neurons it shows. per side and movement: totals, to tell how much is left
        CellNeurons.Init(0, W.CellCount);
        CellAlive.Init(0, W.CellCount);
        CellGlow.Init(0.f, W.CellCount);
        const float MidX = (W.MinX + W.MaxX) / 2.f;
        for (int32 i = 0; i < W.NumNeurons; ++i)
        {
            if (W.Cell[i] >= 0)
            {
                ++CellNeurons[W.Cell[i]];
            }
            if (W.HasPosition[i])
            {
                ++(W.FrontX[i] < MidX ? LeftTotal : RightTotal);
            }
            MovementTotal += W.IsMovement[i];
        }
        CountAlive();
        Picture.Init(FColor(0, 0, 0, 0), W.CellCount);
        Report.AliveNeurons = Brain.AliveNeurons;
    }

    virtual ~FFlyLiveBrainRunner() override
    {
        Shutdown();
    }

    /** starts the thread. false if the platform can't make one */
    bool Launch()
    {
        Thread = FRunnableThread::Create(this, TEXT("FlyLiveBrain"), 0, TPri_Normal);
        return Thread != nullptr;
    }

    /** stops the thread and waits for it */
    void Shutdown()
    {
        if (Thread)
        {
            Thread->Kill(true);   // calls Stop(), then waits for Run() to return
            delete Thread;
            Thread = nullptr;
        }
    }

    // ---- game thread ----

    /** game time passed: the brain owes this much brain time. if it falls more than 100 ms behind, the rest is
     *  dropped (on a slow computer the brain runs in slow motion instead of piling up) */
    void AddTime(double Ms)
    {
        FScopeLock Guard(&Lock);
        OwedMs = FMath::Min(OwedMs + Ms, 100.0);
    }

    void SetSteady(int32 Sense, float LeftHz, float RightHz)
    {
        FScopeLock Guard(&Lock);
        SteadyHz[Sense][0] = FMath::Max(LeftHz, 0.f);
        SteadyHz[Sense][1] = FMath::Max(RightHz, 0.f);
    }

    void Burst(int32 Sense, float LeftHz, float RightHz, float Ms)
    {
        FScopeLock Guard(&Lock);
        Bursts.Add({ Sense, FMath::Max(LeftHz, 0.f), FMath::Max(RightHz, 0.f), Ms });
    }

    void Damage(float X, float Y, float RadiusUm)
    {
        FScopeLock Guard(&Lock);
        Hits.Add({ X, Y, RadiusUm });
    }

    FFlyBrainLiveReport GetReport() const
    {
        FScopeLock Guard(&Lock);
        return Report;
    }

    /** copies the newest live picture into Out. false if there's nothing new since last time */
    bool TakePicture(TArray<FColor>& Out)
    {
        FScopeLock Guard(&Lock);
        if (!bPictureReady)
        {
            return false;
        }
        Out = Picture;
        bPictureReady = false;
        return true;
    }

    // ---- the brain's thread ----

    virtual uint32 Run() override
    {
        const FFlyBrainWiring& W = *Wiring;
        double ThreadBrainMs = 0.0;
        double WallSeconds = 0.0;
        double BrainSecondsTimed = 0.0;
        double MsSincePicture = 0.0;

        while (!bStopping)
        {
            // pick up what the game sent
            double Owed = 0.0;
            TArray<FBurstRequest> NewBursts;
            TArray<FHitRequest> NewHits;
            {
                FScopeLock Guard(&Lock);
                Owed = OwedMs;
                for (int32 Sense = 0; Sense < 2; ++Sense)
                {
                    for (int32 Side = 0; Side < 2; ++Side)
                    {
                        Brain.SteadyChance[Sense][Side] = SteadyHz[Sense][Side] * BrainDtMs / 1000.f;
                    }
                }
                Swap(NewBursts, Bursts);
                Swap(NewHits, Hits);
            }
            for (const FBurstRequest& B : NewBursts)
            {
                Brain.BurstChance[B.Sense][0] = B.LeftHz * BrainDtMs / 1000.f;
                Brain.BurstChance[B.Sense][1] = B.RightHz * BrainDtMs / 1000.f;
                Brain.BurstStepsLeft[B.Sense] = FMath::Max(FMath::RoundToInt(B.Ms / BrainDtMs), 0);
            }
            if (NewHits.Num() > 0)
            {
                for (const FHitRequest& H : NewHits)
                {
                    LiveBrainDamage(W, Brain, H.X, H.Y, H.RadiusUm, Random);
                }
                CountAlive();
            }

            // run what's owed, a few ms at a time so input and the picture stay fresh
            const int32 Steps = (int32)(FMath::Min(Owed, 5.0) / BrainDtMs);
            if (Steps <= 0)
            {
                FPlatformProcess::Sleep(0.001f);
                continue;
            }
            const double Start = FPlatformTime::Seconds();
            for (int32 Step = 0; Step < Steps; ++Step)
            {
                LiveBrainStep(W, Brain, Random);
            }
            const double RanMs = Steps * (double)BrainDtMs;
            WallSeconds += FPlatformTime::Seconds() - Start;
            BrainSecondsTimed += RanMs / 1000.0;
            ThreadBrainMs += RanMs;

            MsSincePicture += RanMs;
            const bool bDrawPicture = MsSincePicture >= 33.0;   // about 30 pictures a second
            if (bDrawPicture)
            {
                DrawPicture((float)MsSincePicture);
                MsSincePicture = 0.0;
            }

            FScopeLock Guard(&Lock);
            OwedMs = FMath::Max(OwedMs - RanMs, 0.0);
            Report.GiantFiberSpikes[0] = Brain.GiantFiberSpikes[0];
            Report.GiantFiberSpikes[1] = Brain.GiantFiberSpikes[1];
            Report.ChaseSpikes[0] = Brain.ChaseSpikes[0];
            Report.ChaseSpikes[1] = Brain.ChaseSpikes[1];
            Report.LoomSpikes = Brain.LoomSpikes;
            Report.SmellSpikes = Brain.SmellSpikes;
            Report.TotalSpikes = Brain.TotalSpikes;
            Report.AliveNeurons = Brain.AliveNeurons;
            Report.AliveLeft = LeftTotal > 0 ? (float)LeftAlive / LeftTotal : 1.f;
            Report.AliveRight = RightTotal > 0 ? (float)RightAlive / RightTotal : 1.f;
            Report.AliveMovement = MovementTotal > 0 ? (float)MovementAlive / MovementTotal : 1.f;
            Report.BrainMs = ThreadBrainMs;
            if (WallSeconds > 0.0)
            {
                Report.SpeedVsRealTime = (float)(BrainSecondsTimed / WallSeconds);
            }
            if (BrainSecondsTimed > 2.0)   // a fresh measure every couple of seconds
            {
                BrainSecondsTimed = 0.0;
                WallSeconds = 0.0;
            }
            if (bDrawPicture)
            {
                Swap(Picture, BackPicture);
                bPictureReady = true;
            }
        }
        return 0;
    }

    virtual void Stop() override
    {
        bStopping = true;
    }

private:
    struct FBurstRequest
    {
        int32 Sense = 0;
        float LeftHz = 0.f;
        float RightHz = 0.f;
        float Ms = 0.f;
    };
    struct FHitRequest
    {
        float X = 0.f;
        float Y = 0.f;
        float RadiusUm = 0.f;
    };

    /** after damage: how much is left, per dot, per side and of the movement neurons, then the lesion drawing */
    void CountAlive()
    {
        const FFlyBrainWiring& W = *Wiring;
        const float MidX = (W.MinX + W.MaxX) / 2.f;
        CellAlive.Init(0, W.CellCount);
        LeftAlive = RightAlive = MovementAlive = 0;
        for (int32 i = 0; i < W.NumNeurons; ++i)
        {
            if (Brain.Dead[i])
            {
                continue;
            }
            if (W.Cell[i] >= 0)
            {
                ++CellAlive[W.Cell[i]];
            }
            if (W.HasPosition[i])
            {
                ++(W.FrontX[i] < MidX ? LeftAlive : RightAlive);
            }
            MovementAlive += W.IsMovement[i];
        }
        DrawLesions();
    }

    /** the damage, drawn like a lesion in a neuroscience figure: the dead neurons drop out (their dots are covered
     *  with the panel's dark, so the tissue looks missing), a thin outline traces the edge where dead tissue meets living,
     *  and faint diagonal hatching fills the inside. a dot that lost only some of its neurons gets dimmer */
    void DrawLesions()
    {
        const FFlyBrainWiring& W = *Wiring;
        LesionPicture.Init(FColor(0, 0, 0, 0), W.CellCount);
        auto IsDead = [this](int32 c) { return CellNeurons[c] > 0 && CellAlive[c] * 2 < CellNeurons[c]; };
        auto IsLiving = [this](int32 c) { return CellNeurons[c] > 0 && CellAlive[c] * 2 >= CellNeurons[c]; };
        const FColor Missing(28, 20, 14, 240);     // a shade darker than the panel: tissue gone
        const FColor Outline(201, 84, 62, 235);    // the cut edge
        const FColor Hatch(122, 52, 40, 200);      // hatching lines
        for (int32 Y = 0; Y < BrainPictureHeight; ++Y)
        {
            for (int32 X = 0; X < BrainPictureWidth; ++X)
            {
                const int32 c = Y * BrainPictureWidth + X;
                if (CellNeurons[c] == 0 || CellAlive[c] == CellNeurons[c])
                {
                    continue;
                }
                if (!IsDead(c))
                {
                    // some of its neurons died: dimmer
                    const float DeadShare = 1.f - (float)CellAlive[c] / CellNeurons[c];
                    LesionPicture[c] = FColor(Missing.R, Missing.G, Missing.B, (uint8)(Missing.A * DeadShare));
                    continue;
                }
                // on the edge: a living neighbor next to it (8 around)
                bool bEdge = false;
                for (int32 NY = FMath::Max(Y - 1, 0); NY <= FMath::Min(Y + 1, BrainPictureHeight - 1) && !bEdge; ++NY)
                {
                    for (int32 NX = FMath::Max(X - 1, 0); NX <= FMath::Min(X + 1, BrainPictureWidth - 1); ++NX)
                    {
                        if (IsLiving(NY * BrainPictureWidth + NX))
                        {
                            bEdge = true;
                            break;
                        }
                    }
                }
                if (bEdge)
                {
                    LesionPicture[c] = Outline;
                }
                else if ((X + Y) % 5 == 0)
                {
                    LesionPicture[c] = Hatch;
                }
                else
                {
                    LesionPicture[c] = Missing;
                }
            }
        }
    }

    /** the live picture: each dot glows warm when its neurons fire, with a little halo so one spike still shows at
     *  HUD size (fading over ~0.25 s), on top of the lesion drawing (DrawLesions) */
    void DrawPicture(float ElapsedMs)
    {
        const FFlyBrainWiring& W = *Wiring;
        BackPicture.SetNumUninitialized(W.CellCount);
        const float Fade = FMath::Exp(-ElapsedMs / 250.f);
        for (int32 c = 0; c < W.CellCount; ++c)
        {
            CellGlow[c] = CellGlow[c] * Fade + (float)Brain.CellSpikes[c];
            Brain.CellSpikes[c] = 0;
        }
        for (int32 c = 0; c < W.CellCount; ++c)
        {
            if (CellNeurons[c] == 0)
            {
                BackPicture[c] = FColor(0, 0, 0, 0);
                continue;
            }
            // its own glow plus some of its 4 neighbors'
            const int32 X = c % BrainPictureWidth;
            const int32 Y = c / BrainPictureWidth;
            float Around = 0.f;
            Around += X > 0 ? CellGlow[c - 1] : 0.f;
            Around += X < BrainPictureWidth - 1 ? CellGlow[c + 1] : 0.f;
            Around += Y > 0 ? CellGlow[c - BrainPictureWidth] : 0.f;
            Around += Y < BrainPictureHeight - 1 ? CellGlow[c + BrainPictureWidth] : 0.f;
            const float Glow = FMath::Min(CellGlow[c] + 0.4f * Around, 1.f);
            // the lesion drawing under, warm glow over it
            const FColor& Mark = LesionPicture[c];
            const FLinearColor Lesion(Mark.R / 255.f, Mark.G / 255.f, Mark.B / 255.f, Mark.A / 255.f);
            const FLinearColor Lit(1.f, 0.87f, 0.47f, Glow);
            const float A = Lit.A + Lesion.A * (1.f - Lit.A);
            if (A <= 0.003f)
            {
                BackPicture[c] = FColor(0, 0, 0, 0);
                continue;
            }
            const float R = (Lit.R * Lit.A + Lesion.R * Lesion.A * (1.f - Lit.A)) / A;
            const float G = (Lit.G * Lit.A + Lesion.G * Lesion.A * (1.f - Lit.A)) / A;
            const float B = (Lit.B * Lit.A + Lesion.B * Lesion.A * (1.f - Lit.A)) / A;
            BackPicture[c] = FColor((uint8)(R * 255.f), (uint8)(G * 255.f), (uint8)(B * 255.f), (uint8)(A * 255.f));
        }
    }

    // ---- only the brain's thread touches these ----
    TSharedPtr<const FFlyBrainWiring> Wiring;
    FFlyLiveBrain Brain;
    FRandomStream Random;
    TArray<int32> CellNeurons;
    TArray<int32> CellAlive;
    TArray<float> CellGlow;
    TArray<FColor> BackPicture;
    TArray<FColor> LesionPicture;
    int32 LeftTotal = 0, RightTotal = 0, MovementTotal = 0;
    int32 LeftAlive = 0, RightAlive = 0, MovementAlive = 0;

    // ---- shared, guarded by Lock ----
    mutable FCriticalSection Lock;
    double OwedMs = 0.0;
    float SteadyHz[2][2] = { { 0.f, 0.f }, { 0.f, 0.f } };
    TArray<FBurstRequest> Bursts;
    TArray<FHitRequest> Hits;
    FFlyBrainLiveReport Report;
    TArray<FColor> Picture;
    bool bPictureReady = false;

    FRunnableThread* Thread = nullptr;
    std::atomic<bool> bStopping { false };
};
// ---- LIVE RUNNER END ----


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

    /** Fly.TestBossBrain: the boss's live brain on this computer: how fast it runs, smell -> attack, swing -> dodge,
        and what 10 hits of brain damage do to it. freezes the editor for a few seconds while it runs */
    void BrainRunBossTest()
    {
        const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Brains"), TEXT("boss.bin"));
        TArray<uint8> Bytes;
        FFlyBrainWiring W;
        if (!FFileHelper::LoadFileToArray(Bytes, *Path) || !BrainParse(Bytes, W))
        {
            UE_LOG(Logfruit_fly_game, Error, TEXT("Fly.TestBossBrain: couldn't load %s"), *Path);
            return;
        }

        // speed and smell: 2 s of brain time smelling the banana up close
        FFlyLiveBrain L;
        FRandomStream R(7);
        LiveBrainReset(W, L);
        L.SteadyChance[1][0] = L.SteadyChance[1][1] = 0.15f * BrainDtMs / 1000.f;
        const double Start = FPlatformTime::Seconds();
        int32 Attacks = 0;
        int64 ChaseSeen = 0;
        int32 LastChaseStep = -100000;
        for (int32 Step = 0; Step < 20000; ++Step)
        {
            LiveBrainStep(W, L, R);
            const int64 Chase = L.ChaseSpikes[0] + L.ChaseSpikes[1];
            if (Chase > ChaseSeen)
            {
                Attacks += (Step - LastChaseStep) > 1500 ? 1 : 0;   // a new burst = 150 ms since the last chase spike
                LastChaseStep = Step;
                ChaseSeen = Chase;
            }
        }
        const double Seconds = FPlatformTime::Seconds() - Start;
        UE_LOG(Logfruit_fly_game, Display, TEXT("Fly.TestBossBrain: %d neurons, %d connections. runs at %.1fx real time on this computer (needs 1x; below 1 the boss thinks in slow motion)"),
            W.NumNeurons, W.Targets.Num(), 2.0 / FMath::Max(Seconds, 0.0001));
        UE_LOG(Logfruit_fly_game, Display, TEXT("Fly.TestBossBrain: smelling the banana up close for 2 s -> %d attacks (chase neuron bursts)"), Attacks);

        // dodging: a swing from each side, 20 tries each
        auto Dodges = [&W](const FFlyLiveBrain& From, int32 Side)
        {
            int32 Count = 0;
            for (int32 Try = 0; Try < 20; ++Try)
            {
                FFlyLiveBrain Copy = From;
                FRandomStream TryRandom(100 + Try);
                Copy.BurstChance[0][Side] = 2.f * BrainDtMs / 1000.f;
                Copy.BurstChance[0][1 - Side] = 0.f;
                Copy.BurstStepsLeft[0] = 1000;
                const int64 Before = Copy.GiantFiberSpikes[0] + Copy.GiantFiberSpikes[1];
                for (int32 Step = 0; Step < 2500; ++Step)
                {
                    LiveBrainStep(W, Copy, TryRandom);
                    if (Copy.GiantFiberSpikes[0] + Copy.GiantFiberSpikes[1] > Before)
                    {
                        ++Count;
                        break;
                    }
                }
            }
            return Count;
        };
        FFlyLiveBrain Healthy;
        LiveBrainReset(W, Healthy);
        UE_LOG(Logfruit_fly_game, Display, TEXT("Fly.TestBossBrain: healthy, swing up close -> dodged %d of 20 from its LEFT, %d of 20 from its RIGHT (C++ test outside Unreal: about 5 and 19)"),
            Dodges(Healthy, 0), Dodges(Healthy, 1));

        // 10 hits of brain damage, spread over the head
        FRandomStream Aim(3);
        for (int32 Hit = 0; Hit < 10; ++Hit)
        {
            const float X = FMath::Lerp(W.MinX, W.MaxX, Aim.FRandRange(0.1f, 0.9f));
            const float Y = FMath::Lerp(W.MinY, W.MaxY, Aim.FRandRange(0.1f, 0.9f));
            LiveBrainDamage(W, Healthy, X, Y, 38.f, Aim);
        }
        UE_LOG(Logfruit_fly_game, Display, TEXT("Fly.TestBossBrain: after 10 hits: %d of %d neurons alive (%.0f%%), dodged %d of 20 from its LEFT, %d of 20 from its RIGHT"),
            Healthy.AliveNeurons, W.NumNeurons, 100.f * Healthy.AliveNeurons / W.NumNeurons, Dodges(Healthy, 0), Dodges(Healthy, 1));
    }

    FAutoConsoleCommand BrainBossTestCommand(
        TEXT("Fly.TestBossBrain"),
        TEXT("Runs the boss brain here: speed, smell -> attack, swing -> dodge, then 10 hits of brain damage."),
        FConsoleCommandDelegate::CreateStatic(&BrainRunBossTest));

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
    if (Runner.IsValid())
    {
        // living: a burst on top of whatever it's already doing, and the getters count from now
        Runner->Burst((int32)Sense, LeftHz, RightHz, PokeMs);
        LastReport = Runner->GetReport();
        PokeStart = LastReport;
        PokeWindowEndMs = LastReport.BrainMs + RunMs;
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
    PokeWindowEndMs = 0.0;   // living: the decision window closes, the brain itself keeps running
}

bool UFlyBrainComponent::IsRunning() const
{
    return Runner.IsValid() ? LastReport.BrainMs < PokeWindowEndMs : RunStepsLeft > 0;
}

int32 UFlyBrainComponent::GetGiantFiberSpikes(EFlyBrainSide Side) const
{
    const int32 S = (int32)Side;
    return Runner.IsValid() ? (int32)(LastReport.GiantFiberSpikes[S] - PokeStart.GiantFiberSpikes[S]) : State.GiantFiberSpikes[S];
}

int32 UFlyBrainComponent::GetChaseSpikes(EFlyBrainSide Side) const
{
    const int32 S = (int32)Side;
    return Runner.IsValid() ? (int32)(LastReport.ChaseSpikes[S] - PokeStart.ChaseSpikes[S]) : State.ChaseSpikes[S];
}

int32 UFlyBrainComponent::GetLoomSpikes() const
{
    return Runner.IsValid() ? (int32)(LastReport.LoomSpikes - PokeStart.LoomSpikes) : State.LoomSpikes;
}

int32 UFlyBrainComponent::GetSmellSpikes() const
{
    return Runner.IsValid() ? (int32)(LastReport.SmellSpikes - PokeStart.SmellSpikes) : State.SmellSpikes;
}

int32 UFlyBrainComponent::GetAliveNeuronCount() const
{
    return (Runner.IsValid() || LastReport.AliveNeurons > 0) ? LastReport.AliveNeurons : GetNeuronCount();
}

UTexture2D* UFlyBrainComponent::GetLivePicture() const
{
    return LivePicture;
}

bool UFlyBrainComponent::StartLiving()
{
    if (Runner.IsValid())
    {
        return true;
    }
    if (!Wiring.IsValid())
    {
        UE_LOG(Logfruit_fly_game, Warning, TEXT("FlyBrain: can't start living, no brain loaded"));
        return false;
    }

    TSharedPtr<FFlyLiveBrainRunner> NewRunner = MakeShared<FFlyLiveBrainRunner>(Wiring, Random.RandRange(1, MAX_int32 - 1));
    if (!NewRunner->Launch())
    {
        UE_LOG(Logfruit_fly_game, Warning, TEXT("FlyBrain: couldn't start the brain's thread"));
        return false;
    }
    Runner = NewRunner;
    LastReport = Runner->GetReport();
    PokeStart = LastReport;
    PokeWindowEndMs = 0.0;
    bSpeedLogged = false;

    LivePicture = UTexture2D::CreateTransient(BrainPictureWidth, BrainPictureHeight, PF_B8G8R8A8);
    if (LivePicture)
    {
        LivePicture->Filter = TF_Bilinear;
        LivePicture->SRGB = true;
        LivePicture->UpdateResource();
    }
    UE_LOG(Logfruit_fly_game, Log, TEXT("FlyBrain: %s is living: %d neurons running nonstop on their own thread"),
        GetOwner() ? *GetOwner()->GetName() : TEXT("?"), Wiring->NumNeurons);
    return true;
}

void UFlyBrainComponent::StopLiving()
{
    if (Runner.IsValid())
    {
        Runner->Shutdown();
        Runner.Reset();
    }
    PokeWindowEndMs = 0.0;
}

void UFlyBrainComponent::SetSteadySense(EFlyBrainSense Sense, float LeftHz, float RightHz)
{
    if (Runner.IsValid())
    {
        Runner->SetSteady((int32)Sense, LeftHz, RightHz);
    }
}

void UFlyBrainComponent::DamageBrain(float AcrossX, float AcrossY, float RadiusUm)
{
    if (!Runner.IsValid() || !Wiring.IsValid())
    {
        return;
    }
    const FFlyBrainWiring& W = *Wiring;
    const float X = FMath::Lerp(W.MinX, W.MaxX, (FMath::Clamp(AcrossX, -1.f, 1.f) + 1.f) / 2.f);
    const float Y = FMath::Lerp(W.MinY, W.MaxY, (FMath::Clamp(AcrossY, -1.f, 1.f) + 1.f) / 2.f);
    Runner->Damage(X, Y, RadiusUm);
}

void UFlyBrainComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopLiving();
    Super::EndPlay(EndPlayReason);
}

void UFlyBrainComponent::BeginDestroy()
{
    StopLiving();   // in case EndPlay never ran (e.g. the editor closing)
    Super::BeginDestroy();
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

    if (Runner.IsValid())
    {
        // living: hand the brain this frame's game time (paused game = paused brain), read back what it did
        Runner->AddTime(FMath::Min((double)DeltaTime * 1000.0, 100.0));
        LastReport = Runner->GetReport();
        if (!bSpeedLogged && LastReport.BrainMs > 3000.0)
        {
            bSpeedLogged = true;
            UE_LOG(Logfruit_fly_game, Log, TEXT("FlyBrain: %s's brain thread runs at %.1fx real time%s"),
                GetOwner() ? *GetOwner()->GetName() : TEXT("?"), LastReport.SpeedVsRealTime,
                LastReport.SpeedVsRealTime < 1.f ? TEXT(" - too slow, it thinks in slow motion on this computer") : TEXT(""));
        }

        // new live picture: copy it to the texture (the render thread frees the copy when it's done with it)
        TArray<FColor> Picture;
        if (LivePicture && Runner->TakePicture(Picture) && Picture.Num() == BrainPictureWidth * BrainPictureHeight)
        {
            const int32 Size = Picture.Num() * (int32)sizeof(FColor);
            uint8* Data = new uint8[Size];
            FMemory::Memcpy(Data, Picture.GetData(), Size);
            FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, BrainPictureWidth, BrainPictureHeight);
            LivePicture->UpdateTextureRegions(0, 1, Region, (uint32)(BrainPictureWidth * sizeof(FColor)), (uint32)sizeof(FColor), Data,
                [](uint8* SrcData, const FUpdateTextureRegion2D* Regions)
                {
                    delete[] SrcData;
                    delete Regions;
                });
        }
        return;
    }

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
