#pragma once

#include "CoreMinimal.h"

// Bot: One extracted PMesh segment, in raw FFX space exactly as the mod captured it. The importer
// applies FFXWorldTransform; nothing here is converted.
struct FFXLevelSegment
{
    uint32 MaterialIndex = 0;

    TArray<FVector3f>    Positions;
    TArray<FVector3f>    Normals;
    TArray<FLinearColor> Colours;
    TArray<FVector2f>    Uvs;
    TArray<uint16>       Indices;
};

// Bot: One placed PMeshInstance: its shape name and its mesh's segments.
struct FFXLevelObject
{
    FString Name;
    TArray<FFXLevelSegment> Segments;
};

// Bot: One entry of the room's field effect table, in raw FFX space like the segments. Definition is
// the content key shared by every room running the same effect; Reach counts those rooms.
struct FFXLevelFieldEffectEntry
{
    uint16 EntryIndex = 0;
    uint64 Definition = 0;
    uint16 Reach = 0;
    uint16 ScriptId = 0;

    FVector3f Position = FVector3f::ZeroVector;
    FVector3f Rotation = FVector3f::ZeroVector;
    FVector3f Scale    = FVector3f::OneVector;

    // Bot: What the entry's program draws, e.g. "mesh + sprites", "lens flare".
    FString Kind;
};

// Bot: A parsed 'FXLV' v2 payload, the flat binary the mod's LevelPayloadWriter emits on demand.
struct FFXBRIDGE_API FFXLevelPayload
{
    FString ClusterPath;
    TArray<FFXLevelObject> Objects;
    TArray<FFXLevelFieldEffectEntry> FieldEffectEntries;

    static bool Load(const FString& FilePath, FFXLevelPayload& Out, FString& Error);
};
