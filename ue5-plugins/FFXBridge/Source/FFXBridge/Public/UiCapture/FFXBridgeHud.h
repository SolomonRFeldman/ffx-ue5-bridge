#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "FFXMirrorTexture.h"
#include "PostProcess/FFXScreenFilterState.h"
#include "UiCapture/FFXMirrorTextureImporter.h"
#include "FFXBridgeHud.generated.h"

// Draws the mod's mirrored 2D layers over UE5's frame.
UCLASS()
class FFXBRIDGE_API AFFXBridgeHud : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

    void SetCover(int32 Slot, const FLinearColor& InCover) { Covers[Slot] = InCover; }

private:
    FLinearColor Covers[FFXScreenFilterFrame::SlotCount] = { FLinearColor::Transparent };

    UPROPERTY()
    TObjectPtr<UFFXMirrorTexture> UnderFadeTexture;

    UPROPERTY()
    TObjectPtr<UFFXMirrorTexture> OverFadeTexture;

    FFXMirrorTextureImporter UnderFadeImporter{ TEXT("FFX_UE5_UIMirrorUnderFade"), 2560, 1440 };
    FFXMirrorTextureImporter OverFadeImporter{ TEXT("FFX_UE5_UIMirrorOverFade"), 2560, 1440 };

    float LastAcquireAttemptTime = -1000.0f;

    void RetryAcquireTextures();

    void DrawFullScreen(UTexture* Texture);
};
