#include "UiCapture/FFXBridgeHud.h"
#include "Engine/Canvas.h"

namespace
{
    constexpr int32 MirrorIndexMemorySize = 64;
    constexpr int32 MirrorIndexOffset = 0;
}

void AFFXBridgeHud::DrawHUD()
{
    Super::DrawHUD();

    RetryAcquireTextures();

    if (!Canvas)
    {
        return;
    }

    DrawFullScreen(CurrentBuffer(UnderFadeBuffers, UnderFadeIndex));

    if (FadeCover.A > 0.0f)
    {
        DrawRect(FadeCover, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY);
    }

    DrawFullScreen(CurrentBuffer(OverFadeBuffers, OverFadeIndex));
}

UTexture* AFFXBridgeHud::CurrentBuffer(
    TObjectPtr<UFFXMirrorTexture>* Buffers, FFXSharedMemoryChannel& Index) const
{
    return Buffers[Index.ReadUInt32(MirrorIndexOffset) % BufferCount];
}

void AFFXBridgeHud::DrawFullScreen(UTexture* Texture)
{
    if (!Texture)
    {
        return;
    }

    DrawTexture(Texture, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY, 0.0f, 0.0f, 1.0f, 1.0f);
}

void AFFXBridgeHud::RetryAcquireTextures()
{
    float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    if (Now - LastAcquireAttemptTime < 3.0f)
    {
        return;
    }

    LastAcquireAttemptTime = Now;

    AcquireLayer(UnderFadeBuffers, UnderFadeIndex, UnderFadeImporter);
    AcquireLayer(OverFadeBuffers, OverFadeIndex, OverFadeImporter);
}

void AFFXBridgeHud::AcquireLayer(
    TObjectPtr<UFFXMirrorTexture>* Buffers, FFXSharedMemoryChannel& Index,
    const FFXMirrorTextureImporter& Importer)
{
    for (int32 Buffer = 0; Buffer < BufferCount; ++Buffer)
    {
        if (!Buffers[Buffer])
        {
            Buffers[Buffer] = Importer.TryAcquireBuffer(this, Buffer);
        }

        // The producer cycles through every buffer, so the layer waits until they are all open.
        if (!Buffers[Buffer])
        {
            return;
        }
    }

    if (!Index.IsOpen())
    {
        Index.Open(*FString::Printf(TEXT("%sIndex"), Importer.GetSharedName()), MirrorIndexMemorySize, false);
    }
}
