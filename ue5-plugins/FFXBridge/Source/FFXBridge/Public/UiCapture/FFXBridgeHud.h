#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "FFXMirrorTexture.h"
#include "FFXSharedMemoryChannel.h"
#include "UiCapture/FFXMirrorTextureImporter.h"
#include "FFXBridgeHud.generated.h"

// Draws the mod's mirrored 2D layers over UE5's frame. Each layer is double buffered by the
// producer, which publishes the index of the buffer it finished last.
UCLASS()
class FFXBRIDGE_API AFFXBridgeHud : public AHUD
{
    GENERATED_BODY()

public:
    static constexpr int32 BufferCount = 2;

    virtual void DrawHUD() override;

    void SetFadeCover(const FLinearColor& InCover) { FadeCover = InCover; }

private:
    FLinearColor FadeCover = FLinearColor::Transparent;

    UPROPERTY()
    TObjectPtr<UFFXMirrorTexture> UnderFadeBuffers[BufferCount];

    UPROPERTY()
    TObjectPtr<UFFXMirrorTexture> OverFadeBuffers[BufferCount];

    FFXSharedMemoryChannel UnderFadeIndex;
    FFXSharedMemoryChannel OverFadeIndex;

    FFXMirrorTextureImporter UnderFadeImporter{ TEXT("FFX_UE5_UIMirrorUnderFade"), 2560, 1440 };
    FFXMirrorTextureImporter OverFadeImporter{ TEXT("FFX_UE5_UIMirrorOverFade"), 2560, 1440 };

    float LastAcquireAttemptTime = -1000.0f;

    void RetryAcquireTextures();

    void AcquireLayer(TObjectPtr<UFFXMirrorTexture>* Buffers, FFXSharedMemoryChannel& Index,
                      const FFXMirrorTextureImporter& Importer);

    UTexture* CurrentBuffer(TObjectPtr<UFFXMirrorTexture>* Buffers, FFXSharedMemoryChannel& Index) const;

    void DrawFullScreen(UTexture* Texture);
};
