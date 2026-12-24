#include "Settings/FFXUpscalerSettings.h"

#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

#define LOCTEXT_NAMESPACE "FFXUpscalerSettings"

const FName FFXUpscalerSettings::UpscalerKey(TEXT("core.graphics.upscaler"));
const FName FFXUpscalerSettings::UpscalerQualityKey(TEXT("core.graphics.upscaler_quality"));
const FName FFXUpscalerSettings::ResolutionScaleKey(TEXT("core.graphics.resolution_scale"));

namespace
{
    const FName UpscalerGraphicsPage(TEXT("graphics"));
    const FName UpscalerGraphicsSection(TEXT("general"));

    struct FUpscalerChoice
    {
        EFFXUpscaler Upscaler;
        FName Id;
    };

    const TArray<FUpscalerChoice> Upscalers =
    {
        { EFFXUpscaler::Tsr, TEXT("tsr") },
        { EFFXUpscaler::Fsr, TEXT("fsr") },
    };

    struct FQualityChoice
    {
        EFFXUpscalerQuality Quality;
        FName Id;
    };

    const TArray<FQualityChoice> Qualities =
    {
        { EFFXUpscalerQuality::UltraPerformance, TEXT("ultra_performance") },
        { EFFXUpscalerQuality::Performance, TEXT("performance") },
        { EFFXUpscalerQuality::Balanced, TEXT("balanced") },
        { EFFXUpscalerQuality::Quality, TEXT("quality") },
        { EFFXUpscalerQuality::Native, TEXT("native") },
    };

    FName IdOf(EFFXUpscaler Upscaler)
    {
        return Upscalers.FindByPredicate([Upscaler](const FUpscalerChoice& Each) { return Each.Upscaler == Upscaler; })->Id;
    }

    FName IdOf(EFFXUpscalerQuality Quality)
    {
        return Qualities.FindByPredicate([Quality](const FQualityChoice& Each) { return Each.Quality == Quality; })->Id;
    }

    FFFXSettingDefinition UpscalerSetting(bool bFsrSupported)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXUpscalerSettings::UpscalerKey;
        Setting.Page = UpscalerGraphicsPage;
        Setting.Section = UpscalerGraphicsSection;
        Setting.Order = 1;
        Setting.DisplayName = LOCTEXT("Upscaler", "Upscaler");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Options.Add({ IdOf(EFFXUpscaler::Tsr), LOCTEXT("Tsr", "TSR") });
        if (bFsrSupported) Setting.Options.Add({ IdOf(EFFXUpscaler::Fsr), LOCTEXT("Fsr", "FSR") });
        Setting.Default = FFFXSettingValue::OfChoice(IdOf(bFsrSupported ? EFFXUpscaler::Fsr : EFFXUpscaler::Tsr));
        return Setting;
    }

    FFFXSettingDefinition UpscalerQualitySetting()
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXUpscalerSettings::UpscalerQualityKey;
        Setting.Page = UpscalerGraphicsPage;
        Setting.Section = UpscalerGraphicsSection;
        Setting.Order = 2;
        Setting.DisplayName = LOCTEXT("UpscalerQuality", "Upscaler quality");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Options =
        {
            { IdOf(EFFXUpscalerQuality::UltraPerformance), LOCTEXT("UltraPerformance", "Ultra performance") },
            { IdOf(EFFXUpscalerQuality::Performance), LOCTEXT("Performance", "Performance") },
            { IdOf(EFFXUpscalerQuality::Balanced), LOCTEXT("Balanced", "Balanced") },
            { IdOf(EFFXUpscalerQuality::Quality), LOCTEXT("QualityPreset", "Quality") },
            { IdOf(EFFXUpscalerQuality::Native), LOCTEXT("Native", "Native") },
        };
        Setting.Default = FFFXSettingValue::OfChoice(IdOf(UFFXGameUserSettings::DefaultUpscalerQuality));
        return Setting;
    }

    FFFXSettingDefinition ResolutionScaleSetting()
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXUpscalerSettings::ResolutionScaleKey;
        Setting.Page = UpscalerGraphicsPage;
        Setting.Section = UpscalerGraphicsSection;
        Setting.Order = 3;
        Setting.DisplayName = LOCTEXT("ResolutionScale", "Resolution scale");
        Setting.Kind = EFFXSettingKind::Number;
        Setting.Max = 100.0;
        Setting.Units = LOCTEXT("Percent", "%");
        Setting.WidgetHint = TEXT("Slider");
        Setting.Default = FFFXSettingValue::OfNumber(UFFXGameUserSettings::ScreenPercentageOf(UFFXGameUserSettings::DefaultUpscalerQuality));
        Setting.DerivedFrom.Key = FFXUpscalerSettings::UpscalerQualityKey;
        for (const FQualityChoice& Each : Qualities) Setting.DerivedFrom.Numbers.Add(Each.Id, UFFXGameUserSettings::ScreenPercentageOf(Each.Quality));
        return Setting;
    }
}

FName FFXUpscalerSettings::GetOwner() const
{
    return UFFXSettingsSubsystem::CoreOwner;
}

TArray<FFFXSettingDefinition> FFXUpscalerSettings::GetSettings() const
{
    return { UpscalerSetting(UFFXGameUserSettings::IsFsrSupported()), UpscalerQualitySetting(), ResolutionScaleSetting() };
}

bool FFXUpscalerSettings::Has(FName Key) const
{
    return Key == UpscalerKey || Key == UpscalerQualityKey || Key == ResolutionScaleKey;
}

FFFXSettingValue FFXUpscalerSettings::GetValue(FName Key) const
{
    if (Key == ResolutionScaleKey) return FFFXSettingValue::OfNumber(UFFXGameUserSettings::ScreenPercentageOf(UserSettings.GetUpscalerQuality()));
    return FFFXSettingValue::OfChoice(Key == UpscalerKey ? IdOf(UserSettings.GetUpscaler()) : IdOf(UserSettings.GetUpscalerQuality()));
}

void FFXUpscalerSettings::SetValue(FName Key, const FFFXSettingValue& Value)
{
    if (Key == UpscalerKey)
    {
        UserSettings.SetUpscaler(Upscalers.FindByPredicate([&Value](const FUpscalerChoice& Each) { return Each.Id == Value.Choice; })->Upscaler);
    }
    else
    {
        UserSettings.SetUpscalerQuality(Qualities.FindByPredicate([&Value](const FQualityChoice& Each) { return Each.Id == Value.Choice; })->Quality);
    }
}

void FFXUpscalerSettings::Apply()
{
    UserSettings.ApplyAndSave();
}

#undef LOCTEXT_NAMESPACE
