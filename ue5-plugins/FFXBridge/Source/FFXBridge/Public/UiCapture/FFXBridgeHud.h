#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "FFXMirrorTexture.h"
#include "UiCapture/FFXMirrorTextureImporter.h"
#include "FFXBridgeHud.generated.h"

// Draws the FFX mod's live mirror of its own composited UI full-screen every frame.
UCLASS()
class FFXBRIDGE_API AFFXBridgeHud : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    UPROPERTY()
    TObjectPtr<UFFXMirrorTexture> MirrorTexture;

    FFXMirrorTextureImporter MirrorTextureImporter;
    float LastMirrorAcquireAttemptTime = -1000.0f;

    void RetryAcquireMirrorTexture();
};
