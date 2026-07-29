#pragma once

#include "CoreMinimal.h"
#include "FFXSharedData.generated.h"

USTRUCT(BlueprintType)
struct FFXSharedData
{
    GENERATED_BODY()

    uint32 Frame = 0;
    float Delta = 0.0f;

    FMatrix ViewMatrix = FMatrix::Identity;
    FMatrix ProjectionMatrix = FMatrix::Identity;
    FMatrix ViewProjectionMatrix = FMatrix::Identity;

    FVector WorldPosition = FVector::ZeroVector;
    FVector Forward = FVector::ForwardVector;

    float NearClip = 0.0f;
    float FarClip = 0.0f;

    uint32 Flags = 0;

    FVector CharacterPosition = FVector::ZeroVector;
};

class FFXSharedMemoryReader
{
public:
    bool Open();
    void Close();
    bool Read(FFXSharedData& OutData);

private:
    void* MappedPtr = nullptr;
    void* Handle = nullptr;
};

constexpr TCHAR FFX_SHARED_MEMORY_NAME[] = TEXT("FFX_UE5_Data");
constexpr int32 FFX_SHARED_MEMORY_SIZE = 256 + 4096 * 64;

namespace FFXSharedOffsets
{
    constexpr int32 Frame    = 0;
    constexpr int32 Delta    = 4;
    constexpr int32 View     = 8;
    constexpr int32 Proj     = 72;
    constexpr int32 VP       = 136;
    constexpr int32 Pos      = 200;
    constexpr int32 Fwd      = 212;
    constexpr int32 NearFar  = 224;
    constexpr int32 Flags    = 232;
    constexpr int32 CharPos  = 236;
}
