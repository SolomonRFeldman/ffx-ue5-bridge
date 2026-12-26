#include "Levels/FFXRoomPreview.h"

#if WITH_EDITOR

#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "LevelExtract/FFXLevelProxyImport.h"
#include "LevelInstance/LevelInstanceActor.h"
#include "LevelInstance/LevelInstanceSubsystem.h"
#include "Levels/FFXRoomReplacementComponent.h"
#include "Levels/FFXRoomReplacementSummary.h"
#include "Levels/FFXRoomRoles.h"
#include "Misc/CoreDelegates.h"
#include "Misc/PackageName.h"
#include "Mods/FFXModLoadOrder.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "UObject/UObjectGlobals.h"

namespace
{
    TUniquePtr<FFXRoomPreview> ActivePreview;

    ALevelInstance* SpawnPreview(UWorld& World, const FString& PackageName)
    {
        const FString Label = TEXT("Preview ") + FPackageName::GetShortName(PackageName);
        FActorSpawnParameters Params;
        Params.ObjectFlags = RF_Transient;
        Params.bHideFromSceneOutliner = true;
        Params.InitialActorLabel = Label;

        // Bot: Spawning registers the instance with no world asset yet, so it asks for no load; ask once the asset is set.
        ALevelInstance* Preview = World.SpawnActor<ALevelInstance>(Params);
        const FSoftObjectPath WorldPath(PackageName + TEXT(".") + FPackageName::GetShortName(PackageName));
        if (!Preview->SetWorldAsset(TSoftObjectPtr<UWorld>(WorldPath)))
        {
            Preview->Destroy();
            return nullptr;
        }
        Preview->LoadLevelInstance();
        if (ULevelInstanceSubsystem* LevelInstances = World.GetSubsystem<ULevelInstanceSubsystem>())
            LevelInstances->OnUpdateStreamingState();
        return Preview;
    }
}

void FFXRoomPreview::Register()
{
    ActivePreview = MakeUnique<FFXRoomPreview>();
    ActivePreview->Bind();
}

void FFXRoomPreview::Unregister()
{
    if (!ActivePreview) return;
    ActivePreview->Unbind();
    ActivePreview.Reset();
}

FFXRoomPreview& FFXRoomPreview::Get()
{
    return *ActivePreview;
}

void FFXRoomPreview::Bind()
{
    FEditorDelegates::MapChange.AddRaw(this, &FFXRoomPreview::OnMapChange);
    FEditorDelegates::PostSaveWorldWithContext.AddRaw(this, &FFXRoomPreview::OnWorldSaved);
    FEditorDelegates::PreBeginPIE.AddRaw(this, &FFXRoomPreview::OnBeginPIE);
    FEditorDelegates::EndPIE.AddRaw(this, &FFXRoomPreview::OnEndPIE);
    FEditorDelegates::CancelPIE.AddRaw(this, &FFXRoomPreview::OnCancelPIE);
    FEditorDelegates::PostUndoRedo.AddRaw(this, &FFXRoomPreview::OnUndoRedo);
    FCoreUObjectDelegates::OnObjectPropertyChanged.AddRaw(this, &FFXRoomPreview::OnObjectChanged);
    FCoreDelegates::GetOnPostEngineInit().AddRaw(this, &FFXRoomPreview::OnEngineReady);
}

void FFXRoomPreview::Unbind()
{
    FEditorDelegates::MapChange.RemoveAll(this);
    FEditorDelegates::PostSaveWorldWithContext.RemoveAll(this);
    FEditorDelegates::PreBeginPIE.RemoveAll(this);
    FEditorDelegates::EndPIE.RemoveAll(this);
    FEditorDelegates::CancelPIE.RemoveAll(this);
    FEditorDelegates::PostUndoRedo.RemoveAll(this);
    FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
    FCoreDelegates::GetOnPostEngineInit().RemoveAll(this);
    if (GEngine)
    {
        GEngine->OnLevelActorAdded().RemoveAll(this);
        GEngine->OnLevelActorDeleted().RemoveAll(this);
    }
}

void FFXRoomPreview::OnEngineReady()
{
    GEngine->OnLevelActorAdded().AddRaw(this, &FFXRoomPreview::OnActorAddedOrDeleted);
    GEngine->OnLevelActorDeleted().AddRaw(this, &FFXRoomPreview::OnActorAddedOrDeleted);
    Rebuild();
}

void FFXRoomPreview::OnMapChange(uint32 Flags)
{
    // Bot: The torn-down world takes the previews with it; the next change brings the new world.
    if (Flags & MapChangeEventFlags::WorldTornDown)
    {
        HiddenActors.Reset();
        for (FLevel& Level : Levels) Level.Instance.Reset();
        return;
    }
    if (Flags & MapChangeEventFlags::NewMap) Rebuild();
}

void FFXRoomPreview::OnWorldSaved(UWorld* World, FObjectPostSaveContext)
{
    if (World == EditorWorld() && World->GetOutermost()->GetName() != EditedPackage) Rebuild();
    else Recheck();
}

void FFXRoomPreview::OnBeginPIE(bool)
{
    bInPIE = true;
    ClearPreviews();
    OnChanged.Broadcast();
}

void FFXRoomPreview::OnEndPIE(bool)
{
    bInPIE = false;
    ShowPreviews();
    Recheck();
}

void FFXRoomPreview::OnCancelPIE()
{
    OnEndPIE(false);
}

void FFXRoomPreview::OnObjectChanged(UObject* Object, FPropertyChangedEvent&)
{
    const UFFXRoomReplacementComponent* Replacement = Cast<UFFXRoomReplacementComponent>(Object);
    if (!bInPIE && Replacement && Replacement->GetWorld() == EditorWorld()) Recheck();
}

void FFXRoomPreview::OnActorAddedOrDeleted(AActor* Actor)
{
    if (!bInPIE && Actor && Actor->GetWorld() == EditorWorld() && !Actor->HasAnyFlags(RF_Transient) && !UFFXRoomReplacementComponent::On(*Actor).IsEmpty())
        RecheckNextTick();
}

void FFXRoomPreview::OnUndoRedo()
{
    if (!bInPIE) RecheckNextTick();
}

// Bot: A deleted actor still sits in its level while its deletion is announced, so its claims would still count.
void FFXRoomPreview::RecheckNextTick()
{
    if (bRecheckQueued || !GEditor) return;
    bRecheckQueued = true;
    GEditor->GetTimerManager()->SetTimerForNextTick([]
    {
        if (!ActivePreview) return;
        ActivePreview->bRecheckQueued = false;
        ActivePreview->Recheck();
    });
}

UWorld* FFXRoomPreview::EditorWorld()
{
    return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
}

void FFXRoomPreview::Rebuild()
{
    ClearPreviews();
    Levels.Reset();
    Room.Reset();
    EditedPackage.Reset();
    bEditedListed = false;

    UWorld* World = EditorWorld();
    if (World)
    {
        EditedPackage = World->GetOutermost()->GetName();
        if (FFXRoomLevelDiscovery::IsRoomLevel(EditedPackage)) Room = FFXLevelProxyImport::RoomFromEditorWorld(World);
    }
    if (Room.IsEmpty())
    {
        OnChanged.Broadcast();
        return;
    }

    for (const FFXRoomLevelAsset& Base : FFXRoomLevelDiscovery::FindBase())
        Levels.Add({ Base, /*bBase*/ true, /*bEdited*/ false, /*bShown*/ true });

    int32 Slash = INDEX_NONE;
    Room.FindLastChar(TEXT('/'), Slash);
    TArray<FFXRoomLevelAsset> RoomLevels = FFXRoomLevelDiscovery::Find(TEXT("_") + Room.RightChop(Slash + 1));
    RoomLevels.StableSort([](const FFXRoomLevelAsset& A, const FFXRoomLevelAsset& B) { return A.Priority < B.Priority; });
    for (const FFXRoomLevelAsset& Level : RoomLevels)
    {
        const bool bEdited = Level.PackageName == EditedPackage;
        bEditedListed |= bEdited;
        Levels.Add({ Level, /*bBase*/ false, bEdited, /*bShown*/ bEdited });
    }

    ShowPreviews();
    Recheck();
}

void FFXRoomPreview::ShowPreviews()
{
    UWorld* World = EditorWorld();
    if (!World || bInPIE) return;

    for (FLevel& Level : Levels)
    {
        if (Level.bShown && !Level.bEdited && !Level.Instance.IsValid())
            Level.Instance = SpawnPreview(*World, Level.Asset.PackageName);
    }
}

void FFXRoomPreview::ClearPreviews()
{
    for (const TWeakObjectPtr<AActor>& Actor : HiddenActors)
    {
        if (Actor.IsValid()) Actor->SetIsTemporarilyHiddenInEditor(false);
    }
    HiddenActors.Reset();

    for (FLevel& Level : Levels)
    {
        if (Level.Instance.IsValid()) Level.Instance->Destroy();
        Level.Instance.Reset();
    }
}

void FFXRoomPreview::SetShown(const FString& PackageName, bool bShown)
{
    FLevel* Level = Levels.FindByPredicate([&PackageName](const FLevel& Each) { return Each.Asset.PackageName == PackageName; });
    if (!Level || Level->bEdited) return;

    Level->bShown = bShown;
    if (!bShown && Level->Instance.IsValid())
    {
        Level->Instance->Destroy();
        Level->Instance.Reset();
    }
    ShowPreviews();
    Recheck();
}

TArray<FString> FFXRoomPreview::GetMovableMods() const
{
    TArray<FString> RoomMods;
    for (const FLevel& Level : Levels)
    {
        const FString Root = FFXModLoadOrder::MountRootOf(Level.Asset.PackageName);
        if (!Level.bBase && Root != FFXModLoadOrder::ProjectRoot) RoomMods.AddUnique(Root);
    }
    return RoomMods;
}

void FFXRoomPreview::MoveMod(const FString& MountRoot, int32 Direction)
{
    const TArray<FString> RoomMods = GetMovableMods();
    const int32 Index = RoomMods.IndexOfByKey(MountRoot);
    const int32 Neighbour = Index + Direction;
    if (Index == INDEX_NONE || !RoomMods.IsValidIndex(Neighbour)) return;

    TArray<FString> Mods = FFXModLoadOrder::Read().GetMods();
    const auto IndexOf = [&Mods](const FString& Root) { return Mods.IndexOfByPredicate([&Root](const FString& Mod) { return Mod.Equals(Root, ESearchCase::IgnoreCase); }); };
    const int32 From = IndexOf(RoomMods[Index]);
    if (From == INDEX_NONE || IndexOf(RoomMods[Neighbour]) == INDEX_NONE) return;

    const FString Moved = Mods[From];
    Mods.RemoveAt(From);
    const int32 To = IndexOf(RoomMods[Neighbour]);
    Mods.Insert(Moved, Direction > 0 ? To + 1 : To);
    if (!FFXModLoadOrder::Write(Mods))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [room-preview] couldn't write %s"), *FFXModLoadOrder::FilePath());
        return;
    }
    UFFXReplacementSubsystem::Get().Publish();

    const FFXModLoadOrder LoadOrder = FFXModLoadOrder::Read();
    for (FLevel& Level : Levels)
    {
        if (!Level.bBase) Level.Asset.Priority = LoadOrder.PriorityOfPackage(Level.Asset.PackageName).Get(Level.Asset.Priority);
    }
    Levels.StableSort([](const FLevel& A, const FLevel& B) { return A.bBase != B.bBase ? A.bBase : A.Asset.Priority < B.Asset.Priority; });
    Recheck();
}

void FFXRoomPreview::Recheck()
{
    for (const TWeakObjectPtr<AActor>& Actor : HiddenActors)
    {
        if (Actor.IsValid()) Actor->SetIsTemporarilyHiddenInEditor(false);
    }
    HiddenActors.Reset();

    UWorld* World = EditorWorld();
    if (Room.IsEmpty() || bInPIE || !World)
    {
        OnChanged.Broadcast();
        return;
    }

    TArray<FFXRoomLevelAsset> Assets;
    TArray<ULevel*> Loaded;
    for (const FLevel& Level : Levels)
    {
        ULevel* Live = Level.bEdited ? World->PersistentLevel.Get() : (Level.Instance.IsValid() ? Level.Instance->GetLoadedLevel() : nullptr);
        if (!Live) continue;

        FFXRoomLevelAsset Asset = Level.Asset;
        if (Level.bEdited) Asset.Claims = FFXRoomReplacementSummary::Of(*Live);
        Assets.Add(MoveTemp(Asset));
        Loaded.Add(Live);
    }

    const TArray<TSet<FName>> Leaving = FFXRoomRoles::Leaving(Assets);
    for (int32 Index = 0; Index < Loaded.Num(); ++Index)
    {
        for (AActor* Actor : Loaded[Index]->Actors)
        {
            if (!IsValid(Actor) || !Leaving[Index].Contains(Actor->GetFName())) continue;
            Actor->SetIsTemporarilyHiddenInEditor(true);
            HiddenActors.Add(Actor);
        }
    }
    OnChanged.Broadcast();
}

#endif
