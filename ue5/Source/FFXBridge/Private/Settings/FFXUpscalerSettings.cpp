#include "Settings/FFXUpscalerSettings.h"

#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

#define LOCTEXT_NAMESPACE "FFXUpscalerSettings"

const FName FFXUpscalerSettings::UpscalerKey(TEXT("core.graphics.upscaler"));
const FName FFXUpscalerSettings::UpscalerQualityKey(TEXT("core.graphics.upscaler_quality"));

namespace
{
    const FName UpscalerGraphicsPage(TEXT("graphics"));

    struct FUpscalerChoice
    {
        EFFXUpscaler Upscaler;
        FName Id;
    };

    const TArray<FUpscalerChoice> Upscalers =
    {
        { EFFXUpscaler::Tsr, TEXT("tsr") },
        { EFFXUpscaler::Dlss, TEXT("dlss") },
    };

    struct FQualityChoice
    {
        EFFXUpscalerQuality Quality;
        FName Id;
    };

    const TArray<FQualityChoice> Qualities =
    {
        { EFFXUpscalerQuality::Native, TEXT("native") },
        { EFFXUpscalerQuality::Quality, TEXT("quality") },
        { EFFXUpscalerQuality::Balanced, TEXT("balanced") },
        { EFFXUpscalerQuality::Performance, TEXT("performance") },
        { EFFXUpscalerQuality::UltraPerformance, TEXT("ultra_performance") },
    };

    FName IdOf(EFFXUpscaler Upscaler)
    {
        return Upscalers.FindByPredicate([Upscaler](const FUpscalerChoice& Each) { return Each.Upscaler == Upscaler; })->Id;
    }

    FName IdOf(EFFXUpscalerQuality Quality)
    {
        return Qualities.FindByPredicate([Quality](const FQualityChoice& Each) { return Each.Quality == Quality; })->Id;
    }

    FFFXSettingDefinition UpscalerSetting(bool bDlssSupported)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXUpscalerSettings::UpscalerKey;
        Setting.Page = UpscalerGraphicsPage;
        Setting.Order = 1;
        Setting.DisplayName = LOCTEXT("Upscaler", "Upscaler");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Options.Add({ IdOf(EFFXUpscaler::Tsr), LOCTEXT("Tsr", "TSR") });
        if (bDlssSupported) Setting.Options.Add({ IdOf(EFFXUpscaler::Dlss), LOCTEXT("Dlss", "DLSS") });
        Setting.Default = FFFXSettingValue::OfChoice(IdOf(bDlssSupported ? EFFXUpscaler::Dlss : EFFXUpscaler::Tsr));
        return Setting;
    }

    FFFXSettingDefinition UpscalerQualitySetting()
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXUpscalerSettings::UpscalerQualityKey;
        Setting.Page = UpscalerGraphicsPage;
        Setting.Order = 2;
        Setting.DisplayName = LOCTEXT("UpscalerQuality", "Upscaler quality");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Options =
        {
            { IdOf(EFFXUpscalerQuality::Native), LOCTEXT("Native", "Native") },
            { IdOf(EFFXUpscalerQuality::Quality), LOCTEXT("QualityPreset", "Quality") },
            { IdOf(EFFXUpscalerQuality::Balanced), LOCTEXT("Balanced", "Balanced") },
            { IdOf(EFFXUpscalerQuality::Performance), LOCTEXT("Performance", "Performance") },
            { IdOf(EFFXUpscalerQuality::UltraPerformance), LOCTEXT("UltraPerformance", "Ultra performance") },
        };
        Setting.Default = FFFXSettingValue::OfChoice(IdOf(UFFXGameUserSettings::DefaultUpscalerQuality));
        return Setting;
    }
}

FName FFXUpscalerSettings::GetOwner() const
{
    return UFFXSettingsSubsystem::CoreOwner;
}

TArray<FFFXSettingDefinition> FFXUpscalerSettings::GetSettings() const
{
    return { UpscalerSetting(UFFXGameUserSettings::IsDlssSupported()), UpscalerQualitySetting() };
}

bool FFXUpscalerSettings::Has(FName Key) const
{
    return Key == UpscalerKey || Key == UpscalerQualityKey;
}

FFFXSettingValue FFXUpscalerSettings::GetValue(FName Key) const
{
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
