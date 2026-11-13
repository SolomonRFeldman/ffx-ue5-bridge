#include "UiCapture/FFXBridgeHud.h"
#include "Engine/Canvas.h"
#include "FFXBridgeComponent.h"
#include "SceneCapture/FFXMirrorRing.h"

namespace
{
    const TCHAR* UnderFadeSharedNameBase = TEXT("FFX_UE5_UIMirrorUnderFade");
    const TCHAR* OverFadeSharedNameBase  = TEXT("FFX_UE5_UIMirrorOverFade");

    constexpr uint32 MirrorWidth  = 2560;
    constexpr uint32 MirrorHeight = 1440;
}

void AFFXBridgeHud::DrawHUD()
{
    Super::DrawHUD();

    if (UnderFadeTextures.Num() != FFXMirrorRing::SlotCount || OverFadeTextures.Num() != FFXMirrorRing::SlotCount)
    {
        RetryAcquireTextures();
    }

    if (!Canvas)
    {
        return;
    }

    UFFXBridgeComponent* BridgeComponent = Bridge.Get();
    const int32 Slot = BridgeComponent ? FFXMirrorRing::SlotOf(BridgeComponent->GetFrameId()) : INDEX_NONE;

    DrawFullScreen(UnderFadeTextures.IsValidIndex(Slot) ? UnderFadeTextures[Slot].Get() : nullptr);

    // Bot: Slot order is FFX's own composite order for simultaneous covers.
    for (const FLinearColor& Cover : Covers)
    {
        if (Cover.A > 0.0f)
        {
            DrawRect(Cover, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY);
        }
    }

    DrawFullScreen(OverFadeTextures.IsValidIndex(Slot) ? OverFadeTextures[Slot].Get() : nullptr);
}

// Bot: The mod replays FFX's own colour blends into a cleared layer, so the layer's colour is already
// multiplied by its coverage; composited as straight alpha, soft-edged art (the title's water banner) darkens by it twice.
void AFFXBridgeHud::DrawFullScreen(UTexture* Texture)
{
    if (!Texture)
    {
        return;
    }

    DrawTexture(Texture, 0.0f, 0.0f, Canvas->SizeX, Canvas->SizeY, 0.0f, 0.0f, 1.0f, 1.0f,
                FLinearColor::White, BLEND_AlphaComposite);
}

void AFFXBridgeHud::RetryAcquireTextures()
{
    float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    if (Now - LastAcquireAttemptTime < 3.0f)
    {
        return;
    }

    LastAcquireAttemptTime = Now;

    AcquireRing(UnderFadeSharedNameBase, UnderFadeTextures, this);
    AcquireRing(OverFadeSharedNameBase, OverFadeTextures, this);
}

void AFFXBridgeHud::AcquireRing(
    const TCHAR* SharedNameBase, TArray<TObjectPtr<UFFXMirrorTexture>>& Ring, UObject* Outer)
{
    if (Ring.Num() == FFXMirrorRing::SlotCount)
    {
        return;
    }

    TArray<TObjectPtr<UFFXMirrorTexture>> Acquired;
    for (int32 Slot = 0; Slot < FFXMirrorRing::SlotCount; ++Slot)
    {
        const FFXMirrorTextureImporter Importer(
            FString::Printf(TEXT("%s%d"), SharedNameBase, Slot), MirrorWidth, MirrorHeight);
        UFFXMirrorTexture* Texture = Importer.TryAcquire(Outer);
        if (!Texture)
        {
            return;
        }
        Acquired.Add(Texture);
    }
    Ring = MoveTemp(Acquired);
}
