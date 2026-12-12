#include "Effects/FFXEffectSource.h"

#include "Effects/FFXEffectDrawCollector.h"

namespace
{
    constexpr int32 FramesBetweenTexturePrunes = 150;

    // Bot: EffectFrame's vertex texture width in the mod.
    constexpr int32 VertexTextureWidth = 16384;
}

FFXEffectSource::FFXEffectSource()
{
    Channel.Open();
}

EFFXFrameTake FFXEffectSource::TryTake(uint32 FrameId, TOptional<FFXEffectRenderer::FFrameData>& Out)
{
    if (FrameId == 0 || FrameId == TakenFrameId || !Channel.IsOpen()) return EFFXFrameTake::Taken;

    FFXEffectFrame Frame;
    if (!Channel.TryGet(FrameId, Frame))
    {
        if (!Channel.HasPassed(FrameId)) return EFFXFrameTake::Pending;

        if (++FramesLost % 300 == 1)
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [effects] frame %u's effects were lost before UE5 read them; it shows none (%d so far)"),
                FrameId, FramesLost);
        }
        TakenFrameId = FrameId;
        Out = FFXEffectRenderer::FFrameData();
        return EFFXFrameTake::Taken;
    }

    TakenFrameId = FrameId;
    TextureCache.Follow(Frame.Session);
    if (Frame.bHasCamera) StreamCamera.Read(Frame.CameraBlock);

    Out = FFXEffectDrawCollector::Collect(Frame, StreamCamera, TextureCache);
    // Bot: An entry is only ever made again taller, so its height tells UE5 to reopen it.
    Out->Vertices = VertexTextures.Find(Frame.Session, FIntPoint(VertexTextureWidth, Frame.VertexRows),
        static_cast<uint16>(Frame.VertexRows), Frame.VertexEntry);

    if (++FramesTaken % FramesBetweenTexturePrunes == 0) TextureCache.PruneUnreferenced();
    return EFFXFrameTake::Taken;
}
