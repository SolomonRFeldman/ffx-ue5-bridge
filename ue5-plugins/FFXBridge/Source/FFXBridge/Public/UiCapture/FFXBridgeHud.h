#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "FFXMirrorTexture.h"
#include "UiCapture/FFXMirrorTextureImporter.h"
#include "FFXBridgeHud.generated.h"

// Draws the mod's mirrored 2D layers over UE5's frame, back to front.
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
    TObjectPtr<UFFXMirrorTexture> MirrorTexture;

    FFXMirrorTextureImporter MirrorTextureImporter{ TEXT("FFX_UE5_UIMirror"), 2560, 1440 };

    float LastAcquireAttemptTime = -1000.0f;

    void RetryAcquireTextures();
    void DrawFullScreen(UTexture* Texture);
};
