#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectDraw.h"
#include "FFXSharedMemoryChannel.h"

// Bot: One of FFX's effect draws: a triangle list in the frame's vertex texture.
struct FFXEffectFrameDraw
{
    uint32 FirstVertex = 0;
    uint32 VertexCount = 0;

    // Bot: INDEX_NONE means an untextured draw - the batch samples white instead.
    int32 TextureId = INDEX_NONE;

    FFXEffectDraw Effect;

    // Bot: Which run of its layer kind's draws this frame; matches FFXFrameLayer::Run.
    uint8 LayerRun = 0;

    // Bot: The level effect it belongs to, by its entry, where FFX has that one on an actor's bone; else INDEX_NONE.
    int32 EntryOnBone = INDEX_NONE;
};

// Bot: An FFX frame's effect draws, the session and pool entry naming its vertex texture (negative when it has no
// vertices) and that texture's height, and the camera FFX drew them with.
struct FFXEffectFrame
{
    uint32 FrameId = 0;
    uint32 Session = 0;
    int32 VertexEntry = INDEX_NONE;
    uint32 VertexRows = 0;

    bool bHasCamera = false;
    float CameraBlock[48] = {};

    TArray<FFXEffectFrameDraw> Draws;
};

// Bot: Reads the effect draws the mod publishes with each frame (EffectFrameChannel in the mod).
class FFXBRIDGE_API FFXEffectFrameChannel
{
public:
    void Open();
    bool IsOpen() const { return Channel.IsOpen(); }

    // Bot: False when the frame isn't among the recent records.
    bool TryGet(uint32 FrameId, FFXEffectFrame& Out) const;

    // Bot: True once a later frame's record is out: the mod publishes in frame order, so FrameId's never comes.
    bool HasPassed(uint32 FrameId) const;

private:
    void ReadRecord(int32 At, FFXEffectFrame& Out) const;

    FFXSharedMemoryChannel Channel;
};
