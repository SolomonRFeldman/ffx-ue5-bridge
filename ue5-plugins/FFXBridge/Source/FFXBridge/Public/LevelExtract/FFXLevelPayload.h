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

// Bot: A parsed 'FXLV' v1 payload, the flat binary the mod's LevelPayloadWriter emits on demand.
struct FFXBRIDGE_API FFXLevelPayload
{
    FString ClusterPath;
    TArray<FFXLevelObject> Objects;

    static bool Load(const FString& FilePath, FFXLevelPayload& Out, FString& Error);
};
