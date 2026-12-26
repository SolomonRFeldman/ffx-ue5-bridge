#include "Menu/FFXSettingHelp.h"

#include "Settings/FFXSettingDefinition.h"

#define LOCTEXT_NAMESPACE "FFXSettingHelp"

namespace
{
    const TMap<FName, FText>& Sentences()
    {
        static const TMap<FName, FText> Each =
        {
            { TEXT("core.graphics.quality"), LOCTEXT("Quality", "Select the graphics quality preset.") },
            { TEXT("core.graphics.upscaler"), LOCTEXT("Upscaler", "Select the upscaler to use.") },
            { TEXT("core.graphics.upscaler_quality"), LOCTEXT("UpscalerQuality", "Select the upscaler's resolution scale preset.") },
            { TEXT("core.graphics.resolution_scale"), LOCTEXT("ResolutionScale", "Percentage of your set resolution that the image is set to before being upscaled.") },
            { TEXT("core.display.frame_cap"), LOCTEXT("FrameCap", "Select the frame rate cap. Recommended to set to 60, 90, or 120 for best frame pacing.") },
            { TEXT("core.display.mode"), LOCTEXT("DisplayMode", "Select your display mode.") },
            { TEXT("core.display.monitor"), LOCTEXT("Monitor", "Select which monitor the game is displayed on.") },
            { TEXT("core.display.resolution"), LOCTEXT("Resolution", "Select the resolution the game displays at.") },
            { TEXT("core.audio.master"), LOCTEXT("Master", "Set the game's global volume.") },
            { TEXT("core.audio.music"), LOCTEXT("Music", "Set the game's music volume.") },
            { TEXT("core.audio.voice"), LOCTEXT("Voice", "Set the game's voice volume.") },
            { TEXT("core.audio.sfx"), LOCTEXT("Sfx", "Set the game's sound effect volume.") },
        };
        return Each;
    }
}

FText FFXSettingHelp::Of(const FFFXSettingDefinition& Definition)
{
    if (Definition.Kind == EFFXSettingKind::Key)
    {
        return FText::Format(Definition.AcceptedKeys.ContainsByPredicate([](const FKey& Each) { return Each.IsGamepadKey(); })
            ? LOCTEXT("Button", "Choose the button for {0}.")
            : LOCTEXT("Key", "Choose the key for {0}."), Definition.DisplayName);
    }
    const FText* Sentence = Sentences().Find(Definition.Key);
    return Sentence ? *Sentence : Definition.Description;
}

#undef LOCTEXT_NAMESPACE
