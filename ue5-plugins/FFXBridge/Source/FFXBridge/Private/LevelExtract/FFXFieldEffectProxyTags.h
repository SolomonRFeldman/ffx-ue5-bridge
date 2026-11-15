#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

// Bot: The tags a field effect proxy carries: FFXFieldEffect, the level name, then the entry index,
// definition and kind under fixed prefixes. The proxy importer writes them; the FFX Effects tab reads
// them back to show a selected proxy's row.
namespace FFXFieldEffectProxyTags
{
    inline const FName Marker(TEXT("FFXFieldEffect"));

    inline constexpr const TCHAR* EntryPrefix      = TEXT("fp:");
    inline constexpr const TCHAR* DefinitionPrefix = TEXT("def:");
    inline constexpr const TCHAR* KindPrefix       = TEXT("kind:");

    struct FIdentity
    {
        FString LevelName;
        FString EntryIndex;
        FString Definition;
        FString Kind;
    };

    inline TArray<FName> Make(const FIdentity& Identity)
    {
        return {
            Marker,
            FName(*Identity.LevelName),
            FName(*(EntryPrefix + Identity.EntryIndex)),
            FName(*(DefinitionPrefix + Identity.Definition)),
            FName(*(KindPrefix + Identity.Kind)),
        };
    }

    // Bot: False for any actor that is not a field effect proxy.
    inline bool TryRead(const AActor& Actor, FIdentity& Out)
    {
        if (!Actor.ActorHasTag(Marker) || Actor.Tags.Num() < 2) return false;

        Out = FIdentity();
        Out.LevelName = Actor.Tags[1].ToString();

        for (const FName& Tag : Actor.Tags)
        {
            const FString Text = Tag.ToString();
            if      (Text.StartsWith(EntryPrefix,      ESearchCase::CaseSensitive)) Out.EntryIndex = Text.Mid(FCString::Strlen(EntryPrefix));
            else if (Text.StartsWith(DefinitionPrefix, ESearchCase::CaseSensitive)) Out.Definition = Text.Mid(FCString::Strlen(DefinitionPrefix));
            else if (Text.StartsWith(KindPrefix,       ESearchCase::CaseSensitive)) Out.Kind       = Text.Mid(FCString::Strlen(KindPrefix));
        }

        return !Out.Definition.IsEmpty();
    }
}
