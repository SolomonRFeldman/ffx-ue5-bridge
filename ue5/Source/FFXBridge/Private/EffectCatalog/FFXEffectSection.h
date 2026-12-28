#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXEffectRule.h"
#include "Editor.h"
#include "Engine/World.h"

class AActor;

// Bot: A row of an FFX Effects section: a heading (bold, with its count), a grouping row, or an effect row (StandIn
// set). LiveKey is a number the section may know the effect by while FFX plays it.
struct FFFXEffectItem
{
    FString Id;
    FString Label;
    FString Detail;
    FString Tooltip;
    bool bHeading = false;
    int64 LiveKey = INDEX_NONE;
    TSharedPtr<IFFXStandInTarget> StandIn;
    TArray<TSharedPtr<FFFXEffectItem>> Children;

    bool IsEffect() const { return StandIn.IsValid(); }
};
using FFFXEffectItemPtr = TSharedPtr<FFFXEffectItem>;

// Bot: A heading row, known by its label.
inline FFFXEffectItemPtr MakeEffectHeading(const FString& Label)
{
    FFFXEffectItemPtr Heading = MakeShared<FFFXEffectItem>();
    Heading->Id = Label;
    Heading->Label = Label;
    Heading->bHeading = true;
    return Heading;
}

// Bot: What changed when a section read FFX's live state.
struct FFFXEffectLiveChange
{
    bool bRowsAdded = false;
    bool bNewlyPlayed = false;
};

// Bot: A world subsystem of the editor's play session, where the effects FFX plays are known; null outside play.
template <typename T>
const T* FindPlaySubsystem()
{
    const UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
    return World ? World->GetSubsystem<T>() : nullptr;
}

// Bot: One family of the FFX Effects tab (battle effects, spells, level effects): its rows from Dump FFX's catalog
// and, while a play session follows FFX, which are playing.
class IFFXEffectSection
{
public:
    virtual ~IFFXEffectSection() = default;

    virtual FText SearchHint() const = 0;
    virtual FText DetailHeader() const = 0;

    // Bot: Re-reads the catalog from the last Dump FFX.
    virtual void Reload() = 0;
    virtual TArray<FFFXEffectItemPtr> Build() const = 0;
    virtual TArray<FString> ExpandedAtStart() const { return {}; }

    // Bot: The Id of the row an editor actor stands for (an FFX Proxies marker), empty for any other actor.
    virtual FString RowIdOf(const AActor& Actor) const { return FString(); }

    virtual bool ShowsPlaying() const { return false; }
    virtual FFFXEffectLiveChange ReadLive() { return {}; }
    virtual int32 Playing(const FFFXEffectItem& Effect) const { return 0; }
    virtual bool PlayedThisSession(const FFFXEffectItem& Effect) const { return false; }

    virtual FText Summary() const = 0;
    virtual FText SummaryTooltip() const = 0;
    virtual bool HasProblem() const = 0;
};

#endif
