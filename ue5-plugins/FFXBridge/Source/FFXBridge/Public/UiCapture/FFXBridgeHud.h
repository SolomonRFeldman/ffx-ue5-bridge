#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "FFXMirrorTexture.h"
#include "PostProcess/FFXScreenFilterState.h"
#include "UiCapture/FFXMirrorTextureImporter.h"
#include "FFXBridgeHud.generated.h"

class UFFXBridgeComponent;

// Draws the mod's mirrored 2D layers over UE5's frame.
UCLASS()
class FFXBRIDGE_API AFFXBridgeHud : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

    void SetCover(int32 Slot, const FLinearColor& InCover) { Covers[Slot] = InCover; }

    void SetBridge(UFFXBridgeComponent* InBridge) { Bridge = InBridge; }

private:
    FLinearColor Covers[FFXScreenFilterFrame::SlotCount] = { FLinearColor::Transparent };

    UPROPERTY()
    TWeakObjectPtr<UFFXBridgeComponent> Bridge;

    UPROPERTY()
    TArray<TObjectPtr<UFFXMirrorTexture>> UnderFadeTextures;

    UPROPERTY()
    TArray<TObjectPtr<UFFXMirrorTexture>> OverFadeTextures;

    float LastAcquireAttemptTime = -1000.0f;

    void RetryAcquireTextures();

    static void AcquireRing(const TCHAR* SharedNameBase, TArray<TObjectPtr<UFFXMirrorTexture>>& Ring, UObject* Outer);

    void DrawFullScreen(UTexture* Texture);
};
