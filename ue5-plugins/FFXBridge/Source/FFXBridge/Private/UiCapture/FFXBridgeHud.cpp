#include "UiCapture/FFXBridgeHud.h"
#include "Engine/Canvas.h"

void AFFXBridgeHud::DrawHUD()
{
    Super::DrawHUD();

    if (!UiTexture || !IggyTexture)
    {
        RetryAcquireTextures();
    }

    if (!Canvas)
    {
        return;
    }

    DrawFullScreen(UiTexture);

    if (FadeCover.A > 0.0f)
    {
        DrawRect(FadeCover, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY);
    }

    DrawFullScreen(IggyTexture);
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

    if (!UiTexture)   UiTexture   = UiImporter.TryAcquire(this);
    if (!IggyTexture) IggyTexture = IggyImporter.TryAcquire(this);
}
