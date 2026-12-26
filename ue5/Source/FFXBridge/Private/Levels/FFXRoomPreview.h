#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Levels/FFXRoomLevelDiscovery.h"
#include "UObject/ObjectSaveContext.h"

class AActor;
class ALevelInstance;
class UWorld;
struct FPropertyChangedEvent;

// Bot: The editor's room preview: around the open room level it loads the base level and the room's other levels as
// transient Level Instances, which are never saved, and hides in the view only the actors whose claims a higher mod
// keeps, as the game would remove them. The base shows by default, so a room level is never edited in the dark.
class FFXRoomPreview
{
public:
    struct FLevel
    {
        FFXRoomLevelAsset Asset;
        bool bBase = false;
        bool bEdited = false;
        bool bShown = false;
        TWeakObjectPtr<ALevelInstance> Instance;
    };

    static void Register();
    static void Unregister();
    static FFXRoomPreview& Get();

    // Bot: FFX's name for the open level's room ("map/bsil/bsil05"); empty when the open level isn't a room level.
    const FString& GetRoom() const { return Room; }
    const FString& GetEditedPackage() const { return EditedPackage; }
    // Bot: Whether the open level's mod is in Mods/loadorder; if not, the editor never streams it.
    bool IsEditedListed() const { return bEditedListed; }
    // Bot: The base first, then the room's levels in load order, lowest priority first.
    const TArray<FLevel>& GetLevels() const { return Levels; }

    void SetShown(const FString& PackageName, bool bShown);
    // Bot: The room's mods listed in Mods/loadorder, lowest priority first; the project always ranks below them.
    TArray<FString> GetMovableMods() const;
    // Bot: Moves a mod one place among this room's mods in Mods/loadorder, -1 toward lower priority and +1 toward higher,
    // past its neighbour only; every other mod keeps its place.
    void MoveMod(const FString& MountRoot, int32 Direction);

    FSimpleMulticastDelegate OnChanged;

private:
    FString Room;
    FString EditedPackage;
    bool bEditedListed = false;
    TArray<FLevel> Levels;
    TArray<TWeakObjectPtr<AActor>> HiddenActors;
    bool bInPIE = false;
    bool bRecheckQueued = false;

    void Bind();
    void Unbind();
    void Rebuild();
    void ShowPreviews();
    void ClearPreviews();
    void Recheck();

    void OnEngineReady();
    void OnMapChange(uint32 Flags);
    void OnWorldSaved(UWorld* World, FObjectPostSaveContext Context);
    void OnBeginPIE(bool bSimulating);
    void OnEndPIE(bool bSimulating);
    void OnCancelPIE();
    void OnUndoRedo();
    void RecheckNextTick();
    void OnObjectChanged(UObject* Object, FPropertyChangedEvent& Event);
    void OnActorAddedOrDeleted(AActor* Actor);
    static UWorld* EditorWorld();
};

#endif
