#include "MapEnvironmentPopulator.h"

#include "EnvironmentPlacer.h"
#include "MapArrays.h"

#include "Components/SceneComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"
#include "Misc/GuardValue.h"

#if WITH_EDITOR
#include "Editor.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Brush.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "GrantMoneyGameMode.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "TileMapRenderer.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"
#endif

// ---------------------------------------------------------------------------
// Shared helpers (used by both runtime generation and level export).
// Free functions that only touch the populator's PUBLIC members, so no header
// changes are needed.
// ---------------------------------------------------------------------------
namespace
{
    // Marks every actor the exporter creates.
    const FName ExportTag(TEXT("MapEnvPopulatorExport"));

    // The resolved result of one placement run.
    struct FResolvedLayout
    {
        int32 WeightSeed = 0;
        TArray<int32> RuleIndices;                          // index into Rules
        TArray<int32> Seeds;                                // parallel to RuleIndices
        TArray<TArray<FEnvironmentPlacement>> Placements;   // parallel to RuleIndices
    };

    // Picks seeds (random unless locked), filters unusable rules, and runs the
    // joint placement pass. Rule settings stored on the actor are never changed.
    bool ResolveLayout(
        AMapEnvironmentPopulator& Self,
        const FGrantMoneyMapData& MapData,
        FResolvedLayout& Out)
    {
        Out = FResolvedLayout();

        Self.LastUsedWeightSeed = Self.bRandomizeSeedsOnPlay
            ? FMath::RandRange(1, MAX_int32 - 1)
            : Self.WeightSeed;

        Out.WeightSeed = Self.LastUsedWeightSeed;

        UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator: weight seed %d (%s)."),
            Out.WeightSeed, Self.bRandomizeSeedsOnPlay ? TEXT("random") : TEXT("fixed"));

        TArray<FEnvironmentSettings> EffectiveSettings;

        for (int32 i = 0; i < Self.Rules.Num(); ++i)
        {
            const FEnvironmentAssetRule& Rule = Self.Rules[i];

            if (!Rule.bEnabled)
            {
                continue;
            }

            if (!Rule.ActorClass && !Rule.Mesh)
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("MapEnvironmentPopulator: rule '%s' has no Mesh or Actor Class. Skipped."), *Rule.Label);
                continue;
            }

            if (Rule.Settings.PlaceableTileIds.Num() == 0)
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("MapEnvironmentPopulator: rule '%s' has no Placeable Tile Ids, so nothing will be placed."),
                    *Rule.Label);
                continue;
            }

            FEnvironmentSettings Effective = Rule.Settings;

            if (Self.bRandomizeSeedsOnPlay)
            {
                Effective.Seed = FMath::RandRange(1, MAX_int32 - 1);
            }

            UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator: rule '%s' seed %d."),
                *Rule.Label, Effective.Seed);

            EffectiveSettings.Add(Effective);
            Out.RuleIndices.Add(i);
            Out.Seeds.Add(Effective.Seed);
        }

        // EffectiveSettings is complete, so these pointers stay valid.
        TArray<FEnvironmentRuleInput> Inputs;
        Inputs.Reserve(EffectiveSettings.Num());

        for (int32 k = 0; k < EffectiveSettings.Num(); ++k)
        {
            FEnvironmentRuleInput Input;
            Input.Settings = &EffectiveSettings[k];
            Input.Weight = Self.Rules[Out.RuleIndices[k]].Weight;
            Inputs.Add(Input);
        }

        if (!FEnvironmentPlacer::PopulateRules(MapData, Inputs, Out.WeightSeed, Out.Placements))
        {
            UE_LOG(LogTemp, Error, TEXT("MapEnvironmentPopulator: map data was invalid."));
            return false;
        }

        return true;
    }

    // Local-space (relative to the populator) transforms for one rule.
    void BuildTransforms(
        const FEnvironmentAssetRule& Rule,
        const TArray<FEnvironmentPlacement>& Placements,
        int32 Seed,
        float TileSize,
        TArray<FTransform>& Out)
    {
        Out.Reset();

        UStaticMesh* Mesh = Rule.Mesh;
        const bool bUseActor = (Rule.ActorClass != nullptr);

        // Visual-only randomness (yaw, scale) uses its own stream so it can
        // never influence placement. Both values are always drawn, in a fixed
        // order, so toggling bRandomYaw does not change the scale sequence.
        FRandomStream Visual(static_cast<int32>(static_cast<uint32>(Seed) ^ 0x9E3779B9u));

        const float ScaleLo = FMath::Min(Rule.ScaleVariation.X, Rule.ScaleVariation.Y);
        const float ScaleHi = FMath::Max(Rule.ScaleVariation.X, Rule.ScaleVariation.Y);

        FBoxSphereBounds Bounds(ForceInit);

        if (Mesh)
        {
            Bounds = Mesh->GetBounds();
        }

        Out.Reserve(Placements.Num());

        for (const FEnvironmentPlacement& P : Placements)
        {
            const float YawRoll = Visual.FRand();
            const float ScaleRoll = Visual.FRand();

            const float Yaw = Rule.bRandomYaw ? YawRoll * 360.0f : 0.0f;
            float Uniform = Rule.Scale * FMath::Lerp(ScaleLo, ScaleHi, ScaleRoll);

            // TileMapRenderer puts cell (X,Y)'s CENTER at (X*TileSize, Y*TileSize),
            // so a multi-cell footprint's center is offset by (Footprint-1)/2 cells.
            const float CenterX = (P.CellX + (P.FootprintCells - 1) * 0.5f) * TileSize;
            const float CenterY = (P.CellY + (P.FootprintCells - 1) * 0.5f) * TileSize;

            const FRotator Rotation(0.0f, Yaw, 0.0f);
            FVector Location(CenterX, CenterY, Rule.ZOffset);

            if (!bUseActor && Mesh)
            {
                if (Rule.bFitToFootprint)
                {
                    const float MeshSize = FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * 2.0f;

                    if (MeshSize > KINDA_SMALL_NUMBER)
                    {
                        Uniform *= (P.FootprintCells * TileSize * Rule.FitFill) / MeshSize;
                    }
                }

                // Bounds center onto the cell center, bounds bottom onto the ground.
                const FVector Offset(-Bounds.Origin.X, -Bounds.Origin.Y, -(Bounds.Origin.Z - Bounds.BoxExtent.Z));
                Location += Rotation.RotateVector(Offset * Uniform);
            }

            Out.Emplace(Rotation, Location, FVector(Uniform));
        }
    }
}

// ---------------------------------------------------------------------------
// Runtime behavior
// ---------------------------------------------------------------------------

AMapEnvironmentPopulator::AMapEnvironmentPopulator()
{
    PrimaryActorTick.bCanEverTick = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;
}

void AMapEnvironmentPopulator::BeginPlay()
{
    Super::BeginPlay();
    Populate();
}

void AMapEnvironmentPopulator::ClearPopulated()
{
    for (const TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& Component : RuleComponents)
    {
        if (Component)
        {
            Component->DestroyComponent();
        }
    }

    RuleComponents.Reset();

    for (const TObjectPtr<AActor>& SpawnedActor : SpawnedActors)
    {
        if (IsValid(SpawnedActor))
        {
            SpawnedActor->Destroy();
        }
    }

    SpawnedActors.Reset();
}

void AMapEnvironmentPopulator::Populate()
{
    ClearPopulated();

    FGrantMoneyMapData MapData;

    if (!FMapArrays::GetMap(LevelToRender, MapData))
    {
        UE_LOG(LogTemp, Error,
            TEXT("MapEnvironmentPopulator: level %d is not registered in MapArrays."), LevelToRender);
        return;
    }

    // Print this level's tile table, and which rules use each tile (with their
    // weights), so Placeable Tile Ids can be chosen.
    for (int32 TileId = 1; TileId < 64; ++TileId)
    {
        const TCHAR* Path = FMapArrays::GetTileAsset(LevelToRender, TileId);

        if (!Path)
        {
            continue;
        }

        FString Users;
        int32 UserCount = 0;

        for (int32 i = 0; i < Rules.Num(); ++i)
        {
            if (Rules[i].bEnabled && Rules[i].Settings.PlaceableTileIds.Contains(TileId))
            {
                Users += (UserCount > 0 ? TEXT(", ") : TEXT(""))
                    + FString::Printf(TEXT("%s (weight %.2f)"), *Rules[i].Label, Rules[i].Weight);
                ++UserCount;
            }
        }

        UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator: Level %d Tile ID %d = %s [used by: %s]"),
            LevelToRender, TileId, Path, UserCount > 0 ? *Users : TEXT("no rule"));

        if (UserCount > 1)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("MapEnvironmentPopulator: Tile ID %d is shared by several rules. Cells are split between them by Weight and objects will not overlap."),
                TileId);
        }
    }

    if (Rules.Num() == 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("MapEnvironmentPopulator: no Rules configured. Add a rule in the Details panel."));
        return;
    }

    FResolvedLayout Layout;

    if (!ResolveLayout(*this, MapData, Layout))
    {
        return;
    }

    int32 Total = 0;

    for (int32 k = 0; k < Layout.RuleIndices.Num(); ++k)
    {
        Total += PopulateRule(Layout.RuleIndices[k], Layout.Placements[k], Layout.Seeds[k]);
    }

    UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator finished. Placed %d assets across %d rules (Level %d)."),
        Total, Layout.RuleIndices.Num(), LevelToRender);
}

int32 AMapEnvironmentPopulator::PopulateRule(int32 RuleIndex, const TArray<FEnvironmentPlacement>& Placements, int32 Seed)
{
    const FEnvironmentAssetRule& Rule = Rules[RuleIndex];

    UStaticMesh* Mesh = Rule.Mesh;
    const bool bUseActor = (Rule.ActorClass != nullptr);

    if (!Rule.bEnabled || (!bUseActor && !Mesh))
    {
        return 0;
    }

    TArray<FTransform> Transforms;
    BuildTransforms(Rule, Placements, Seed, TileSize, Transforms);

    if (Transforms.Num() == 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("MapEnvironmentPopulator: rule '%s' placed 0 assets (Seed %d, Density %.2f, Weight %.2f). Check its Placeable Tile Ids and Weight."),
            *Rule.Label, Seed, Rule.Settings.Density, Rule.Weight);
        return 0;
    }

    if (bUseActor)
    {
        UWorld* World = GetWorld();

        if (!World)
        {
            return 0;
        }

        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

        for (const FTransform& Local : Transforms)
        {
            const FTransform WorldTransform = Local * GetActorTransform();

            if (AActor* Spawned = World->SpawnActor<AActor>(Rule.ActorClass, WorldTransform, Params))
            {
                SpawnedActors.Add(Spawned);
            }
        }
    }
    else
    {
        UHierarchicalInstancedStaticMeshComponent* Component =
            NewObject<UHierarchicalInstancedStaticMeshComponent>(this);

        AddInstanceComponent(Component);
        Component->SetupAttachment(SceneRoot);
        Component->SetStaticMesh(Mesh);

        if (Rule.bCollision)
        {
            Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Component->SetCollisionProfileName(TEXT("BlockAll"));
        }
        else
        {
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }

        Component->RegisterComponent();
        Component->AddInstances(Transforms, false);

        RuleComponents.Add(Component);
    }

    UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator: rule '%s' placed %d assets (Seed %d, Density %.2f, Weight %.2f)."),
        *Rule.Label, Transforms.Num(), Seed, Rule.Settings.Density, Rule.Weight);

    return Transforms.Num();
}

// ---------------------------------------------------------------------------
// Export to a fixed level (editor only)
//
// Design rules, each one answering a failure of the previous implementation:
//  1. The temporary world is ALWAYS released (scope guard), on success and on
//     every early return, so no rooted/standalone world is left behind.
//  2. The world is created with UWorld::CreateWorld(Inactive). No UWorldFactory
//     and no FScopedEditorWorld, so the world is initialized exactly once.
//  3. No runtime generation in the export world (no RebuildMap, no Populate,
//     no populator actor). Assets are BAKED as plain saved components/actors,
//     so nothing re-generates (or doubles up) when the level is played.
//  4. Baked meshes use UInstancedStaticMeshComponent, not HISM, so no async
//     cluster-tree build can be in flight while saving or destroying.
//  5. An existing level is never overwritten or replaced: a free numbered
//     name is chosen instead, so a loaded world is never clobbered.
//  6. The seeds actually used are baked, logged and tagged, and the
//     PlayerStart goes on a free, playable cell above the ground.
// ---------------------------------------------------------------------------
#if WITH_EDITOR

namespace
{
    // Releases the temporary export world no matter how the function exits.
    struct FExportWorldGuard
    {
        UWorld* World = nullptr;

        explicit FExportWorldGuard(UWorld* InWorld) : World(InWorld) {}

        ~FExportWorldGuard()
        {
            if (!World)
            {
                return;
            }

            World->ClearFlags(RF_Standalone | RF_Public);
            World->DestroyWorld(false);

            if (World->IsRooted())
            {
                World->RemoveFromRoot();
            }
        }
    };

    bool IsLevelNameFree(const FString& PackagePath)
    {
        const FString File =
            FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetMapPackageExtension());

        if (FPaths::FileExists(File))
        {
            return false;
        }

        if (FindPackage(nullptr, *PackagePath))
        {
            // Maybe just an unreferenced leftover; collect once and look again.
            CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
            return FindPackage(nullptr, *PackagePath) == nullptr;
        }

        return true;
    }

    bool FillExportWorld(
        const AMapEnvironmentPopulator& Source,
        UWorld* NewWorld,
        const FResolvedLayout& Layout,
        const FGrantMoneyMapData& MapData,
        FString& OutSummary)
    {
        UWorld* SourceWorld = Source.GetWorld();

        // 1) Game mode: keep whatever this level uses (e.g. BP_GrantMoneyGameMode).
        if (AWorldSettings* NewSettings = NewWorld->GetWorldSettings())
        {
            const AWorldSettings* SourceSettings = SourceWorld->GetWorldSettings();

            if (SourceSettings && SourceSettings->DefaultGameMode)
            {
                NewSettings->DefaultGameMode = SourceSettings->DefaultGameMode;
            }
            else
            {
                NewSettings->DefaultGameMode = AGrantMoneyGameMode::StaticClass();
            }
        }

        // 2) Copy the rest of this level (PlayerStart, camera actors, tile map
        //    renderer, lights, ...). Template-spawn copies each actor's own
        //    default components and properties; runtime-only components are
        //    not copied. Populators are skipped on purpose.
        int32 CopiedActors = 0;
        int32 SkippedBrushes = 0;

        for (TActorIterator<AActor> It(SourceWorld); It; ++It)
        {
            AActor* Src = *It;

            if (!IsValid(Src) || Src == &Source)
            {
                continue;
            }

            if (Src->GetLevel() != SourceWorld->PersistentLevel)
            {
                continue;
            }

            // Brushes (including volumes) hold level-private geometry that
            // cannot be copied safely across packages.
            if (Src->IsA<ABrush>())
            {
                ++SkippedBrushes;
                continue;
            }

            if (Src->IsA<AMapEnvironmentPopulator>()
                || Src->IsA<AWorldSettings>()
                || Src->IsA<ALevelScriptActor>()
                || Src->HasAnyFlags(RF_Transient)
                || Src->bIsEditorOnlyActor
                || Src->ActorHasTag(ExportTag))
            {
                continue;
            }

            FActorSpawnParameters Params;
            Params.Template = Src;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

            const FTransform Xform = Src->GetActorTransform();

            if (AActor* Copy = NewWorld->SpawnActor(Src->GetClass(), &Xform, Params))
            {
                Copy->SetActorLabel(Src->GetActorLabel());
                Copy->SetFolderPath(Src->GetFolderPath());
                ++CopiedActors;
            }
            else
            {
                UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator export: could not copy '%s'."),
                    *Src->GetName());
            }
        }

        // 3) Bake each rule's assets as real, saved content.
        int32 BakedAssets = 0;

        for (int32 k = 0; k < Layout.RuleIndices.Num(); ++k)
        {
            const FEnvironmentAssetRule& Rule = Source.Rules[Layout.RuleIndices[k]];
            const int32 Seed = Layout.Seeds[k];

            TArray<FTransform> Transforms;
            BuildTransforms(Rule, Layout.Placements[k], Seed, Source.TileSize, Transforms);

            if (Transforms.Num() == 0)
            {
                continue;
            }

            // Placements are local to the populator; bake them in world space.
            for (FTransform& T : Transforms)
            {
                T = T * Source.GetActorTransform();
            }

            const FName SeedTag(*FString::Printf(TEXT("PopulatorSeed_%d"), Seed));

            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

            if (Rule.ActorClass)
            {
                for (const FTransform& T : Transforms)
                {
                    if (AActor* Spawned = NewWorld->SpawnActor(Rule.ActorClass, &T, Params))
                    {
                        Spawned->Tags.AddUnique(ExportTag);
                        Spawned->Tags.AddUnique(SeedTag);
                        Spawned->SetActorLabel(Rule.Label);
                        Spawned->SetFolderPath(TEXT("Environment"));
                        ++BakedAssets;
                    }
                }

                continue;
            }

            AActor* Holder = NewWorld->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);

            if (!Holder)
            {
                OutSummary = FString::Printf(TEXT("could not create a holder actor for rule '%s'"), *Rule.Label);
                return false;
            }

            USceneComponent* Root = NewObject<USceneComponent>(Holder, TEXT("Root"), RF_Transactional);
            Holder->SetRootComponent(Root);
            Holder->AddInstanceComponent(Root);
            Root->RegisterComponent();

            UInstancedStaticMeshComponent* Instances =
                NewObject<UInstancedStaticMeshComponent>(Holder, TEXT("Instances"), RF_Transactional);

            Holder->AddInstanceComponent(Instances);
            Instances->SetupAttachment(Root);
            Instances->SetStaticMesh(Rule.Mesh);

            if (Rule.bCollision)
            {
                Instances->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                Instances->SetCollisionProfileName(TEXT("BlockAll"));
            }
            else
            {
                Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }

            Instances->RegisterComponent();
            Instances->AddInstances(Transforms, false);

            Holder->Tags.AddUnique(ExportTag);
            Holder->Tags.AddUnique(SeedTag);
            Holder->SetActorLabel(Rule.Label);
            Holder->SetFolderPath(TEXT("Environment"));

            BakedAssets += Transforms.Num();
        }

        // 4) A tile map renderer must exist and point at the same map. It still
        //    draws the ground at runtime, exactly like in PlayGame.
        int32 Renderers = 0;

        for (TActorIterator<ATileMapRenderer> It(NewWorld); It; ++It)
        {
            It->LevelToRender = Source.LevelToRender;
            ++Renderers;
        }

        if (Renderers == 0)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

            if (ATileMapRenderer* Renderer = NewWorld->SpawnActor<ATileMapRenderer>(
                ATileMapRenderer::StaticClass(), Source.GetActorTransform(), Params))
            {
                Renderer->LevelToRender = Source.LevelToRender;
                Renderer->SetActorLabel(TEXT("TileMapRenderer"));
                Renderer->Tags.AddUnique(ExportTag);
                ++Renderers;
            }
        }

        // 5) A PlayerStart on a free, playable cell, above the ground plane.
        bool bHasPlayerStart = false;
        bool bAddedPlayerStart = false;

        for (TActorIterator<APlayerStart> It(NewWorld); It; ++It)
        {
            bHasPlayerStart = true;
            break;
        }

        if (!bHasPlayerStart)
        {
            const int32 W = MapData.Width;
            const int32 H = MapData.Height;

            TArray<uint8> Blocked;
            Blocked.Init(0, W * H);

            for (const TArray<FEnvironmentPlacement>& RulePlacements : Layout.Placements)
            {
                for (const FEnvironmentPlacement& P : RulePlacements)
                {
                    for (int32 X = FMath::Max(0, P.CellX - 1); X <= FMath::Min(W - 1, P.CellX + P.FootprintCells); ++X)
                    {
                        for (int32 Y = FMath::Max(0, P.CellY - 1); Y <= FMath::Min(H - 1, P.CellY + P.FootprintCells); ++Y)
                        {
                            Blocked[X * H + Y] = 1;
                        }
                    }
                }
            }

            int32 BestX = INDEX_NONE;
            int32 BestY = INDEX_NONE;
            int64 BestDist = TNumericLimits<int64>::Max();

            for (int32 X = 0; X < W; ++X)
            {
                for (int32 Y = 0; Y < H; ++Y)
                {
                    if (MapData.Valid[X][Y] == 0 || MapData.Ground[X][Y] == 0 || Blocked[X * H + Y])
                    {
                        continue;
                    }

                    const int64 DX = X - W / 2;
                    const int64 DY = Y - H / 2;
                    const int64 Dist = DX * DX + DY * DY;

                    if (Dist < BestDist)
                    {
                        BestDist = Dist;
                        BestX = X;
                        BestY = Y;
                    }
                }
            }

            if (BestX != INDEX_NONE)
            {
                const FVector Local(BestX * Source.TileSize, BestY * Source.TileSize, 100.0f);
                const FTransform StartXform(Source.GetActorTransform().TransformPosition(Local));

                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

                if (APlayerStart* Start = NewWorld->SpawnActor<APlayerStart>(
                    APlayerStart::StaticClass(), StartXform, Params))
                {
                    Start->SetActorLabel(TEXT("PlayerStart"));
                    Start->Tags.AddUnique(ExportTag);
                    bAddedPlayerStart = true;
                }
            }
            else
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("MapEnvironmentPopulator export: no free playable cell found for a PlayerStart."));
            }
        }

        OutSummary = FString::Printf(
            TEXT("copied %d actors (skipped %d brushes/volumes), baked %d assets from %d rules, %d tile map renderer(s)%s"),
            CopiedActors, SkippedBrushes, BakedAssets, Layout.RuleIndices.Num(), Renderers,
            bAddedPlayerStart ? TEXT(", added a PlayerStart") : TEXT(""));

        return true;
    }
}

void AMapEnvironmentPopulator::ExportFixedLevel()
{
    // Never re-enter (a double click must not start a second export).
    static bool bExporting = false;

    if (bExporting)
    {
        UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator: an export is already running."));
        return;
    }

    TGuardValue<bool> ExportGuard(bExporting, true);

    UWorld* SourceWorld = GetWorld();

    if (!GEditor || !SourceWorld || SourceWorld->IsGameWorld() || GEditor->PlayWorld)
    {
        UE_LOG(LogTemp, Error,
            TEXT("MapEnvironmentPopulator: export only works from the editor while Play is stopped."));
        return;
    }

    FString BasePath = ExportPackagePath;
    BasePath.TrimStartAndEndInline();

    FText Reason;

    if (!BasePath.StartsWith(TEXT("/Game/")) || BasePath.Contains(TEXT(".."))
        || !FPackageName::IsValidLongPackageName(BasePath, false, &Reason))
    {
        UE_LOG(LogTemp, Error,
            TEXT("MapEnvironmentPopulator: export path '%s' is not valid. Use a package path under /Game, for example /Game/Maps/Map_Fixed. %s"),
            *BasePath, *Reason.ToString());
        return;
    }

    // Never overwrite or replace a level: pick the first free name.
    FString PackagePath = BasePath;

    for (int32 Suffix = 2; !IsLevelNameFree(PackagePath); ++Suffix)
    {
        if (Suffix > 500)
        {
            UE_LOG(LogTemp, Error, TEXT("MapEnvironmentPopulator: no free level name found near %s."), *BasePath);
            return;
        }

        PackagePath = FString::Printf(TEXT("%s_%d"), *BasePath, Suffix);
    }

    FGrantMoneyMapData MapData;

    if (!FMapArrays::GetMap(LevelToRender, MapData))
    {
        UE_LOG(LogTemp, Error,
            TEXT("MapEnvironmentPopulator: level %d is not registered in MapArrays."), LevelToRender);
        return;
    }

    // Resolve seeds and placements FIRST, from this actor's own data. The
    // export never regenerates anything inside the new world.
    FResolvedLayout Layout;

    if (!ResolveLayout(*this, MapData, Layout))
    {
        return;
    }

    const FString AssetName = FPackageName::GetShortName(PackagePath);
    UPackage* Package = CreatePackage(*PackagePath);

    if (!Package)
    {
        UE_LOG(LogTemp, Error, TEXT("MapEnvironmentPopulator: could not create package %s."), *PackagePath);
        return;
    }

    UWorld* NewWorld = UWorld::CreateWorld(EWorldType::Inactive, false, FName(*AssetName), Package);

    if (!NewWorld)
    {
        UE_LOG(LogTemp, Error, TEXT("MapEnvironmentPopulator: could not create a world in %s."), *PackagePath);
        return;
    }

    // From here on the world is released on every exit path.
    FExportWorldGuard WorldGuard(NewWorld);

    NewWorld->SetFlags(RF_Public | RF_Standalone);
    Package->SetPackageFlags(PKG_ContainsMap);
    Package->MarkAsFullyLoaded();

    FString Summary;

    if (!FillExportWorld(*this, NewWorld, Layout, MapData, Summary))
    {
        UE_LOG(LogTemp, Error, TEXT("MapEnvironmentPopulator: export failed: %s."), *Summary);
        return;
    }

    const FString Filename =
        FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetMapPackageExtension());

    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);

    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
    SaveArgs.SaveFlags = SAVE_NoError;

    if (!UPackage::SavePackage(Package, NewWorld, *Filename, SaveArgs))
    {
        UE_LOG(LogTemp, Error, TEXT("MapEnvironmentPopulator: failed to save the level to %s."), *Filename);
        return;
    }

    FAssetRegistryModule::AssetCreated(NewWorld);
    Package->ClearDirtyFlag();

    UE_LOG(LogTemp, Warning,
        TEXT("MapEnvironmentPopulator: exported fixed level %s (map %d, weight seed %d): %s."),
        *PackagePath, LevelToRender, Layout.WeightSeed, *Summary);

    for (int32 k = 0; k < Layout.RuleIndices.Num(); ++k)
    {
        UE_LOG(LogTemp, Warning, TEXT("MapEnvironmentPopulator export: rule '%s' seed %d."),
            *Rules[Layout.RuleIndices[k]].Label, Layout.Seeds[k]);
    }
}

#endif // WITH_EDITOR
