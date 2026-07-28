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

struct FFXUIElement
{
    uint8  Kind = 0;
    uint32 Arg0 = 0;
    uint32 Arg1 = 0;
    float  A0 = 0, A1 = 0, A2 = 0, A3 = 0, A4 = 0, A5 = 0;
    uint64 T0 = 0, T1 = 0, T2 = 0;
};

struct FFXUIElementRaw
{
    uint8  Kind;
    uint8  Pad[3];
    uint32 Arg0;
    uint32 Arg1;
    float  A0, A1, A2, A3, A4, A5;
    uint64 T0, T1, T2;
};

static_assert(sizeof(FFXUIElementRaw) == 64, "FFXUIElementRaw must be 64 bytes");

class FFXSharedMemoryReader
{
public:
    bool Open();
    void Close();
    bool Read(FFXSharedData& OutData);
    int32 ScanUIElements(FFXUIElement* OutElements, int32 MaxElements);

private:
    void* MappedPtr = nullptr;
    void* Handle = nullptr;
};

constexpr TCHAR FFX_SHARED_MEMORY_NAME[] = TEXT("FFX_UE5_Data");
constexpr int32 FFX_SHARED_MEMORY_SIZE = 256 + 4096 * 64;
constexpr int32 FFX_UI_HEADER_BYTES = 256;
constexpr int32 FFX_UI_ELEMENT_BYTES = 64;
constexpr int32 FFX_UI_ELEMENT_CAPACITY = 4096;

constexpr uint8 FFX_EK_SHAPE = 0;
constexpr uint8 FFX_EK_FONT  = 1;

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
    constexpr int32 UIElements = 256;
}
