#include "EnvironmentPlacer.h"

#include "MapArrays.h"
#include "Math/RandomStream.h"

namespace
{
    // Flat index for [X][Y] data: X is the outer (column) index.
    FORCEINLINE int32 Idx(int32 X, int32 Y, int32 Height)
    {
        return X * Height + Y;
    }

    // Counts 4-connected components of cells where Walk != 0.
    int32 CountComponents(
        const TArray<uint8>& Walk,
        int32 Width,
        int32 Height,
        TArray<uint8>& Visited,
        TArray<int32>& Stack)
    {
        const int32 Total = Width * Height;
        Visited.Init(0, Total);
        Stack.Reset();

        int32 Components = 0;

        for (int32 Start = 0; Start < Total; ++Start)
        {
            if (!Walk[Start] || Visited[Start])
            {
                continue;
            }

            ++Components;
            Visited[Start] = 1;
            Stack.Add(Start);

            while (Stack.Num() > 0)
            {
                const int32 Cur = Stack.Pop(EAllowShrinking::No);
                const int32 X = Cur / Height;
                const int32 Y = Cur % Height;

                const int32 NX[4] = { X + 1, X - 1, X, X };
                const int32 NY[4] = { Y, Y, Y + 1, Y - 1 };

                for (int32 i = 0; i < 4; ++i)
                {
                    if (NX[i] < 0 || NY[i] < 0 || NX[i] >= Width || NY[i] >= Height)
                    {
                        continue;
                    }

                    const int32 N = Idx(NX[i], NY[i], Height);

                    if (Walk[N] && !Visited[N])
                    {
                        Visited[N] = 1;
                        Stack.Add(N);
                    }
                }
            }
        }

        return Components;
    }

    // Integer hash (avalanche mixer) so neighbouring cells get unrelated rolls.
    FORCEINLINE uint32 MixBits(uint32 V)
    {
        V ^= V >> 16;
        V *= 0x7feb352dU;
        V ^= V >> 15;
        V *= 0x846ca68bU;
        V ^= V >> 16;
        return V;
    }

    // Deterministic per-cell value in [0, 1).
    float CellRoll(int32 X, int32 Y, uint32 Seed)
    {
        const uint32 H = MixBits(
            Seed
            ^ MixBits(static_cast<uint32>(X) * 73856093u)
            ^ MixBits(static_cast<uint32>(Y) * 19349663u + 0x9E3779B9u));

        return static_cast<float>(H >> 8) * (1.0f / 16777216.0f);
    }

    // Usable mask for one rule. A cell is usable if:
    //  - it is placeable for the rule,
    //  - every cell within Pad (Chebyshev) is walkable (out-of-bounds = wall), and
    //  - no walkable-but-NOT-placeable cell (road/path) lies within Clr.
    void BuildUsable(
        int32 W, int32 H, int32 Pad, int32 Clr,
        const TArray<uint8>& Base,
        const TArray<uint8>& Place,
        TArray<uint8>& Usable)
    {
        Usable.Init(0, W * H);

        const int32 Reach = FMath::Max(Pad, Clr);

        for (int32 X = 0; X < W; ++X)
        {
            for (int32 Y = 0; Y < H; ++Y)
            {
                bool bOk = Place[Idx(X, Y, H)] != 0;

                for (int32 DX = -Reach; DX <= Reach && bOk; ++DX)
                {
                    for (int32 DY = -Reach; DY <= Reach; ++DY)
                    {
                        const int32 NX = X + DX;
                        const int32 NY = Y + DY;
                        const bool bInBounds = NX >= 0 && NY >= 0 && NX < W && NY < H;
                        const bool bWalkable = bInBounds && Base[Idx(NX, NY, H)] != 0;

                        const bool bInPad = FMath::Abs(DX) <= Pad && FMath::Abs(DY) <= Pad;
                        const bool bInClr = FMath::Abs(DX) <= Clr && FMath::Abs(DY) <= Clr;

                        if (bInPad && !bWalkable)
                        {
                            bOk = false;
                            break;
                        }

                        if (bInClr && bWalkable && !Place[Idx(NX, NY, H)])
                        {
                            bOk = false;
                            break;
                        }
                    }
                }

                Usable[Idx(X, Y, H)] = bOk ? 1 : 0;
            }
        }
    }

    bool AnySet(const TArray<uint8>& Grid, int32 H, int32 X0, int32 Y0, int32 X1, int32 Y1)
    {
        for (int32 CX = X0; CX <= X1; ++CX)
        {
            for (int32 CY = Y0; CY <= Y1; ++CY)
            {
                if (Grid[Idx(CX, CY, H)])
                {
                    return true;
                }
            }
        }

        return false;
    }

    void FillRect(TArray<uint8>& Grid, int32 H, int32 X0, int32 Y0, int32 X1, int32 Y1, uint8 Value)
    {
        for (int32 CX = X0; CX <= X1; ++CX)
        {
            for (int32 CY = Y0; CY <= Y1; ++CY)
            {
                Grid[Idx(CX, CY, H)] = Value;
            }
        }
    }

    // Records a placement in the occupancy state.
    //  Occupied = footprint cells
    //  Reserved = footprint grown by the placing rule's spacing (its halo)
    //  Walk     = footprint cells become non-walkable
    void Commit(
        const FEnvironmentPlacement& P, int32 Gap, int32 W, int32 H,
        TArray<uint8>& Occupied, TArray<uint8>& Reserved, TArray<uint8>& Walk)
    {
        const int32 F = P.FootprintCells;
        const int32 FX1 = P.CellX + F - 1;
        const int32 FY1 = P.CellY + F - 1;

        FillRect(Occupied, H, P.CellX, P.CellY, FX1, FY1, 1);
        FillRect(Walk, H, P.CellX, P.CellY, FX1, FY1, 0);
        FillRect(
            Reserved, H,
            FMath::Max(0, P.CellX - Gap), FMath::Max(0, P.CellY - Gap),
            FMath::Min(W - 1, FX1 + Gap), FMath::Min(H - 1, FY1 + Gap),
            1);
    }
}

bool FEnvironmentPlacer::Populate(
    const FGrantMoneyMapData& Map,
    const FEnvironmentSettings& Settings,
    TArray<FEnvironmentPlacement>& OutPlacements)
{
    OutPlacements.Reset();

    FEnvironmentRuleInput Input;
    Input.Settings = &Settings;
    Input.Weight = 1.0f;

    TArray<FEnvironmentRuleInput> Inputs;
    Inputs.Add(Input);

    TArray<TArray<FEnvironmentPlacement>> All;

    if (!PopulateRules(Map, Inputs, 0, All))
    {
        return false;
    }

    if (All.Num() > 0)
    {
        OutPlacements = MoveTemp(All[0]);
    }

    return true;
}

bool FEnvironmentPlacer::PopulateRules(
    const FGrantMoneyMapData& Map,
    const TArray<FEnvironmentRuleInput>& Rules,
    int32 OwnershipSeed,
    TArray<TArray<FEnvironmentPlacement>>& OutPlacements)
{
    OutPlacements.Reset();
    OutPlacements.SetNum(Rules.Num());

    if (!Map.IsValid())
    {
        return false;
    }

    const int32 W = Map.Width;
    const int32 H = Map.Height;
    const int32 Total = W * H;
    const int32 N = Rules.Num();

    // 1) Base walkable cells: part of the map AND has a ground tile.
    TArray<uint8> Base;
    Base.Init(0, Total);

    for (int32 X = 0; X < W; ++X)
    {
        for (int32 Y = 0; Y < H; ++Y)
        {
            Base[Idx(X, Y, H)] = (Map.Valid[X][Y] != 0 && Map.Ground[X][Y] != 0) ? 1 : 0;
        }
    }

    // 2) Per-rule placeable masks (walkable AND tile on that rule's allow-list).
    TArray<uint8> Active;
    Active.Init(0, N);

    TArray<float> Weights;
    Weights.Init(0.0f, N);

    TArray<TArray<uint8>> Place;
    Place.SetNum(N);

    for (int32 R = 0; R < N; ++R)
    {
        const FEnvironmentSettings* S = Rules[R].Settings;

        if (!S || S->Density <= 0.0f || Rules[R].Weight <= 0.0f)
        {
            continue;
        }

        Active[R] = 1;
        Weights[R] = Rules[R].Weight;

        const TSet<int32> Allowed(S->PlaceableTileIds);
        Place[R].Init(0, Total);

        for (int32 X = 0; X < W; ++X)
        {
            for (int32 Y = 0; Y < H; ++Y)
            {
                const int32 I = Idx(X, Y, H);
                Place[R][I] = (Base[I] && Allowed.Contains(static_cast<int32>(Map.Ground[X][Y]))) ? 1 : 0;
            }
        }
    }

    // 3) Ownership. A cell that several rules may use is given to exactly one
    //    of them by a seeded, weighted roll. A cell only one rule may use goes
    //    to that rule regardless of its weight.
    TArray<int32> Owner;
    Owner.Init(INDEX_NONE, Total);

    for (int32 X = 0; X < W; ++X)
    {
        for (int32 Y = 0; Y < H; ++Y)
        {
            const int32 I = Idx(X, Y, H);

            float Sum = 0.0f;
            int32 Count = 0;
            int32 Last = INDEX_NONE;

            for (int32 R = 0; R < N; ++R)
            {
                if (Active[R] && Place[R][I])
                {
                    Sum += Weights[R];
                    Last = R;
                    ++Count;
                }
            }

            if (Count == 0)
            {
                continue;
            }

            if (Count == 1)
            {
                Owner[I] = Last;
                continue;
            }

            const float Pick = CellRoll(X, Y, static_cast<uint32>(OwnershipSeed)) * Sum;
            float Acc = 0.0f;
            Owner[I] = Last; // fallback against float rounding

            for (int32 R = 0; R < N; ++R)
            {
                if (Active[R] && Place[R][I])
                {
                    Acc += Weights[R];

                    if (Pick < Acc)
                    {
                        Owner[I] = R;
                        break;
                    }
                }
            }
        }
    }

    // 4) Shared state, carried from rule to rule.
    TArray<uint8> Occupied;
    Occupied.Init(0, Total);

    TArray<uint8> Reserved;
    Reserved.Init(0, Total);

    TArray<uint8> Walk = Base;

    TArray<uint8> Visited;
    TArray<int32> Stack;
    TArray<uint8> Usable;

    for (int32 R = 0; R < N; ++R)
    {
        if (!Active[R])
        {
            continue;
        }

        const FEnvironmentSettings& S = *Rules[R].Settings;

        const int32 F = FMath::Clamp(S.FootprintCells, 1, 16);
        const int32 Pad = FMath::Max(0, S.BorderPaddingCells);
        const int32 Gap = FMath::Max(0, S.MinSpacingCells);
        const int32 Clr = FMath::Max(0, S.PathClearanceCells);
        const float Density = FMath::Clamp(S.Density, 0.0f, 1.0f);

        BuildUsable(W, H, Pad, Clr, Base, Place[R], Usable);

        // Candidate anchors: footprint fully usable AND anchor cell owned by
        // this rule. Fixed X-then-Y order keeps the pre-shuffle list stable.
        TArray<int32> Candidates;

        for (int32 X = 0; X + F <= W; ++X)
        {
            for (int32 Y = 0; Y + F <= H; ++Y)
            {
                if (Owner[Idx(X, Y, H)] != R)
                {
                    continue;
                }

                bool bOk = true;

                for (int32 FX = 0; FX < F && bOk; ++FX)
                {
                    for (int32 FY = 0; FY < F; ++FY)
                    {
                        if (!Usable[Idx(X + FX, Y + FY, H)])
                        {
                            bOk = false;
                            break;
                        }
                    }
                }

                if (bOk)
                {
                    Candidates.Add(Idx(X, Y, H));
                }
            }
        }

        // Seeded Fisher-Yates shuffle.
        FRandomStream Rng(S.Seed);

        for (int32 i = Candidates.Num() - 1; i > 0; --i)
        {
            const int32 J = Rng.RandRange(0, i);
            Candidates.Swap(i, J);
        }

        // Greedy pass on scratch copies of the shared state, so that the
        // density cut below can discard placements without leaving phantom
        // blockers behind. Any prefix of the accepted list is a valid layout.
        TArray<uint8> LocalOcc = Occupied;
        TArray<uint8> LocalRes = Reserved;
        TArray<uint8> LocalWalk = Walk;

        int32 Baseline = S.bPreserveConnectivity
            ? CountComponents(LocalWalk, W, H, Visited, Stack)
            : 0;

        TArray<FEnvironmentPlacement> Accepted;

        for (const int32 Candidate : Candidates)
        {
            const int32 X = Candidate / H;
            const int32 Y = Candidate % H;

            // Footprint must not touch any earlier block's halo (this also
            // enforces the OTHER rules' spacing), and this rule's own spacing
            // must keep clear of every occupied cell.
            if (AnySet(LocalRes, H, X, Y, X + F - 1, Y + F - 1))
            {
                continue;
            }

            if (AnySet(
                LocalOcc, H,
                FMath::Max(0, X - Gap), FMath::Max(0, Y - Gap),
                FMath::Min(W - 1, X + F - 1 + Gap), FMath::Min(H - 1, Y + F - 1 + Gap)))
            {
                continue;
            }

            // Critical path check against everything placed so far, by any rule.
            if (S.bPreserveConnectivity)
            {
                FillRect(LocalWalk, H, X, Y, X + F - 1, Y + F - 1, 0);

                const int32 After = CountComponents(LocalWalk, W, H, Visited, Stack);

                if (After > Baseline)
                {
                    FillRect(LocalWalk, H, X, Y, X + F - 1, Y + F - 1, 1);
                    continue;
                }

                Baseline = After;
            }

            FEnvironmentPlacement Placement;
            Placement.CellX = X;
            Placement.CellY = Y;
            Placement.FootprintCells = F;
            Accepted.Add(Placement);

            Commit(Placement, Gap, W, H, LocalOcc, LocalRes, LocalWalk);
        }

        // Density = fraction of this rule's achievable capacity (ceil so any
        // density > 0 yields at least one block when capacity exists).
        const int32 Target = FMath::Min(
            Accepted.Num(),
            FMath::CeilToInt(Density * static_cast<float>(Accepted.Num())));

        TArray<FEnvironmentPlacement>& Out = OutPlacements[R];
        Out.Append(Accepted.GetData(), Target);

        // Only the kept placements claim space for the next rules.
        for (const FEnvironmentPlacement& P : Out)
        {
            Commit(P, Gap, W, H, Occupied, Reserved, Walk);
        }
    }

    return true;
}
