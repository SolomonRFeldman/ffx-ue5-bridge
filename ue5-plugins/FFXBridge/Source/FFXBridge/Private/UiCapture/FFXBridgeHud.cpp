#include "UiCapture/FFXBridgeHud.h"
#include "Engine/Canvas.h"

void AFFXBridgeHud::DrawHUD()
{
    Super::DrawHUD();

    if (!MirrorTexture)
    {
        RetryAcquireTextures();
    }

    if (!Canvas)
    {
        return;
    }

    DrawFullScreen(MirrorTexture);

    if (FadeCover.A > 0.0f)
    {
        DrawRect(FadeCover, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY);
    }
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

    if (!MirrorTexture) MirrorTexture = MirrorTextureImporter.TryAcquire(this);
}
