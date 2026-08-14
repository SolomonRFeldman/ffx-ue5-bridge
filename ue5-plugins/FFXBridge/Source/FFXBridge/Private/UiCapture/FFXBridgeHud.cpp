#include "UiCapture/FFXBridgeHud.h"
#include "Engine/Canvas.h"

void AFFXBridgeHud::DrawHUD()
{
    Super::DrawHUD();

    if (!UnderFadeTexture || !OverFadeTexture)
    {
        RetryAcquireTextures();
    }

    if (!Canvas)
    {
        return;
    }

    DrawFullScreen(UnderFadeTexture);

    if (FadeCover.A > 0.0f)
    {
        DrawRect(FadeCover, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY);
    }

    DrawFullScreen(OverFadeTexture);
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

    if (!UnderFadeTexture) UnderFadeTexture = UnderFadeImporter.TryAcquire(this);
    if (!OverFadeTexture)  OverFadeTexture  = OverFadeImporter.TryAcquire(this);
}
