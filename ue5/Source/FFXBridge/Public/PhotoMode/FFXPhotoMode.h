#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "FFXPhotoMode.generated.h"

class AFFXFreeCamera;
class UInputAction;
class UInputMappingContext;
class USoundBase;

// Bot: The player flies the camera through the paused game and takes screenshots, with nothing drawn over it. A mod adds its
// own overlay in a widget Blueprint made from this class, and its own keys for the IA_FFXPhoto actions by setting its Input
// Mapping. A menu opens it by adding it to its stack of screens; leaving takes it off again. Only UE5's camera moves: what
// FFX draws stays where it was on the screen. Blueprint API: append only, never rename.
UCLASS(Blueprintable)
class FFXBRIDGE_API UFFXPhotoMode : public UCommonActivatableWidget
{
    GENERATED_BODY()

public:
    UFFXPhotoMode(const FObjectInitializer& ObjectInitializer);

    // Bot: Back to the view and the field of view it opened with.
    UFUNCTION(BlueprintCallable, Category = "FFX|Photo Mode")
    void ResetCamera();

    UFUNCTION(BlueprintCallable, Category = "FFX|Photo Mode")
    void TakeScreenshot();

    UFUNCTION(BlueprintCallable, Category = "FFX|Photo Mode")
    void Leave();

    // Bot: In degrees, kept to what the player's keys can reach.
    UFUNCTION(BlueprintCallable, Category = "FFX|Photo Mode")
    void SetFieldOfView(float Degrees);

    // Bot: 0 while it isn't open.
    UFUNCTION(BlueprintPure, Category = "FFX|Photo Mode")
    float GetFieldOfView() const;

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

    // Bot: Once a screenshot is in Folder. What a mod shows here isn't in the picture.
    UFUNCTION(BlueprintNativeEvent, Category = "FFX|Photo Mode")
    void OnScreenshotSaved(const FString& Folder);

    // Bot: Hides or shows everything it draws.
    virtual void ShowOverlay(bool bShown);

    // Bot: Played as a screenshot is saved. None is silent.
    UPROPERTY(EditDefaultsOnly, Category = "FFX|Photo Mode")
    TObjectPtr<USoundBase> ShutterSound;

    // Bot: The keys, or controller buttons and sticks, that do the action, in the mapping context's order.
    TArray<FKey> KeysOf(const TSoftObjectPtr<UInputAction>& Action, bool bGamepad) const;

private:
    void Bind(const UInputAction* Action, void (UFFXPhotoMode::*Handler)());
    void SetFfxInterfaceShown(bool bShown);
    void ToggleOverlay();

    bool bOverlayShown = true;

    // Bot: Keeps every action loaded, also those a mod's keys leave out.
    UPROPERTY()
    TObjectPtr<UInputMappingContext> FrameworkKeys;

    UPROPERTY()
    TObjectPtr<AFFXFreeCamera> Camera;
};
