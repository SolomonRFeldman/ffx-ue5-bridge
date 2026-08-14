#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "FFXMirrorTexture.h"
#include "UiCapture/FFXMirrorTextureImporter.h"
#include "FFXBridgeHud.generated.h"

// Draws the mod's mirrored 2D layers over UE5's frame.
UCLASS()
class FFXBRIDGE_API AFFXBridgeHud : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

    void SetFadeCover(const FLinearColor& InCover) { FadeCover = InCover; }

private:
    FLinearColor FadeCover = FLinearColor::Transparent;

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
