#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FFXKeyGlyphs.generated.h"

class FFXDataArchive;

// Bot: FFX's own pictures of keys and buttons, cut from the menu sheets in the player's install the first time one is
// asked for. They live in memory only: FFX's art is never saved or shipped.
UCLASS()
class UFFXKeyGlyphs : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // Bot: How tall they are drawn, in their brushes.
    static constexpr float Height = 34.0f;

    // Bot: A controller's button as the controller used last prints it. Null where FFX has no picture of it.
    const FSlateBrush* Find(const FKey& Key);

private:
    void Load();
    void LoadKeyboard(const FFXDataArchive& Archive);
    void LoadPads(const FFXDataArchive& Archive);
    void LoadPlayStation(const FFXDataArchive& Archive);

    bool bLoaded = false;

    // Bot: The mouse's buttons too.
    UPROPERTY()
    TMap<FKey, FSlateBrush> Keyboard;

    UPROPERTY()
    TMap<FKey, FSlateBrush> Xbox;

    UPROPERTY()
    TMap<FKey, FSlateBrush> PlayStation;

    UPROPERTY()
    TMap<FKey, FSlateBrush> Switch;
};
