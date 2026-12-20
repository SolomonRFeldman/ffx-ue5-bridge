#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"
#include "UiCapture/FFXFrameLayers.h"

// Bot: Reads the layer list the mod publishes with each frame's mirrored pixels (FrameLayerChannel in the mod).
class FFXBRIDGE_API FFXFrameLayerChannel
{
public:
    void Open();
    void Close();
    bool IsOpen() const { return Channel.IsOpen(); }

    // Bot: False when the frame isn't among the recent records.
    bool TryGet(uint32 FrameId, FFXFrameLayerList& Out) const;

    // Bot: True once a later frame's record is out: the mod publishes in frame order, so FrameId's never comes.
    bool HasPassed(uint32 FrameId) const;

private:
    void ReadRecord(uint32 Index, FFXFrameLayerList& Out) const;
    // Bot: False once the mod has started overwriting the record written as Sequence.
    bool IsStillWritten(uint32 Sequence) const;

    FFXSharedMemoryChannel Channel;
};

constexpr TCHAR FFX_FRAME_LAYERS_MEMORY_NAME[] = TEXT("FFX_UE5_FrameLayers");
constexpr int32 FFX_FRAME_LAYERS_MEMORY_SIZE = 32768;
constexpr uint32 FFX_FRAME_LAYERS_CAPACITY = 16;

namespace FFXFrameLayerOffsets
{
    constexpr int32 WriteCount   = 0;
    constexpr int32 Records      = 16;
    constexpr int32 RecordStride = 1556;
    constexpr int32 FrameId      = 0;
    constexpr int32 Count        = 4;
    constexpr int32 SceneEntry   = 5;
    constexpr int32 ScreenGeneration = 6;
    constexpr int32 Session      = 8;
    constexpr int32 Width        = 12;
    constexpr int32 Height       = 14;
    constexpr int32 SceneTransparent = 16;
    constexpr int32 Layers       = 20;
    constexpr int32 LayerStride  = 48;
}
