#include "UiCapture/FFXBridgeHud.h"
#include "Engine/Canvas.h"

void AFFXBridgeHud::DrawHUD()
{
    Super::DrawHUD();

    if (!MirrorTexture)
    {
        RetryAcquireMirrorTexture();
    }

    if (MirrorTexture && Canvas)
    {
        DrawTexture(MirrorTexture, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY, 0.0f, 0.0f, 1.0f, 1.0f);
    }
}

void AFFXBridgeHud::RetryAcquireMirrorTexture()
{
    float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    if (Now - LastMirrorAcquireAttemptTime < 3.0f)
    {
        return;
    }

    LastMirrorAcquireAttemptTime = Now;
    MirrorTexture = MirrorTextureImporter.TryAcquire(this);
}
