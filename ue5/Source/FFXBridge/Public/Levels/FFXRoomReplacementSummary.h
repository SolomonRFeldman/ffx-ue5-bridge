#pragma once

#include "CoreMinimal.h"

class ULevel;
struct FAssetData;
enum class EFFXRoomPart : uint8;

// Bot: Everything one actor claims through its FFX Replacement components, as its level's summary keeps it.
struct FFXRoomActorClaims
{
    FName Actor;
    TArray<FString> RoomParts;
    FString LevelName;
    TArray<FString> ShapeNames;
    // Bot: Object paths of other mods' actors.
    TArray<FString> ReplacedActors;
    bool bKeepFFXDrawing = false;
    // Bot: FFX Realized Actors' models that stay FFX's own.
    TArray<FString> ModelsLeftToFFX;
    // Bot: Nothing to show but its claims, so losing one costs it only that one.
    bool bClaimsOnly = false;

    bool operator==(const FFXRoomActorClaims& Other) const
    {
        return Actor == Other.Actor && RoomParts == Other.RoomParts && LevelName == Other.LevelName
            && ShapeNames == Other.ShapeNames && ReplacedActors == Other.ReplacedActors
            && ModelsLeftToFFX == Other.ModelsLeftToFFX && bKeepFFXDrawing == Other.bKeepFFXDrawing && bClaimsOnly == Other.bClaimsOnly;
    }
};

// Bot: A room level's claims, kept in its asset registry entry when the level is saved, so suppression and ownership
// are settled before the level loads.
class FFXBRIDGE_API FFXRoomReplacementSummary
{
public:
    static const FName Tag;

    static TArray<FFXRoomActorClaims> Of(const ULevel& Level);

    // Bot: Unset when the level was saved before it had a summary.
    static TOptional<TArray<FFXRoomActorClaims>> Read(const FAssetData& Asset);

    static FString PartName(EFFXRoomPart Part);

    static FString Write(const TArray<FFXRoomActorClaims>& Claims);

#if WITH_EDITOR
    // Bot: Adds the summary to every room level's registry tags.
    static void Register();
    static void Unregister();
#endif
};
