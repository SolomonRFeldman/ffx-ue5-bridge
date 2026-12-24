#include "Settings/FFXCoreSettings.h"

#include "Display/FFXMonitor.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

#define LOCTEXT_NAMESPACE "FFXCoreSettings"

const FName FFXCoreSettings::DisplayModeKey(TEXT("core.display.mode"));
const FName FFXCoreSettings::MonitorKey(TEXT("core.display.monitor"));
const FName FFXCoreSettings::ResolutionKey(TEXT("core.display.resolution"));
const FName FFXCoreSettings::FrameCapKey(TEXT("core.display.frame_cap"));
const FName FFXCoreSettings::QualityKey(TEXT("core.graphics.quality"));

namespace
{
    const FName CoreGraphicsPage(TEXT("graphics"));
    const FName CoreGraphicsSection(TEXT("general"));

    // Bot: No exclusive fullscreen: it flickers on switching away and gains nothing over borderless under DX12. A save
    // holding it shows as an option that can't be chosen again.
    const FName Borderless(TEXT("borderless"));
    const FName Windowed(TEXT("windowed"));
    const FName ExclusiveFullscreen(TEXT("fullscreen"));

    // Bot: Every preset cap is at least FFX's own 30 per second: the frame clock releases at most one FFX tick per UE5 frame.
    const TArray<float> FrameCaps = { 30.0f, 60.0f, 120.0f, 144.0f, 0.0f };

    // Bot: UE5's overall scalability levels, 0 to 4. A mix of levels reads as custom.
    const TArray<FName> QualityLevels = { TEXT("low"), TEXT("medium"), TEXT("high"), TEXT("epic"), TEXT("cinematic") };
    const FName CustomQuality(TEXT("custom"));
    constexpr int32 EpicQuality = 3;

    FName ResolutionId(FIntPoint Size)
    {
        return FName(FString::Printf(TEXT("%dx%d"), Size.X, Size.Y));
    }

    TOptional<FIntPoint> ResolutionOf(FName Id)
    {
        FString Width;
        FString Height;
        if (!Id.ToString().Split(TEXT("x"), &Width, &Height) || !Width.IsNumeric() || !Height.IsNumeric()) return {};
        return FIntPoint(FCString::Atoi(*Width), FCString::Atoi(*Height));
    }

    const FName UnlimitedFrameCap(TEXT("unlimited"));

    FName FrameCapId(float Cap)
    {
        return Cap > 0.0f ? FName(FString::Printf(TEXT("%g"), Cap)) : UnlimitedFrameCap;
    }

    float FrameCapOf(FName Id)
    {
        return Id == UnlimitedFrameCap ? 0.0f : FCString::Atof(*Id.ToString());
    }

    FText FrameCapLabel(float Cap)
    {
        return Cap > 0.0f ? FText::AsNumber(Cap) : LOCTEXT("Unlimited", "Unlimited");
    }

    FFFXSettingDefinition DisplayModeSetting(bool bCurrentIsExclusive)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXCoreSettings::DisplayModeKey;
        Setting.Page = CoreGraphicsPage;
        Setting.Section = CoreGraphicsSection;
        Setting.Order = 5;
        Setting.DisplayName = LOCTEXT("DisplayMode", "Display mode");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Options =
        {
            { Borderless, LOCTEXT("Borderless", "Borderless") },
            { Windowed, LOCTEXT("Windowed", "Windowed") },
        };
        if (bCurrentIsExclusive) Setting.Options.Add({ ExclusiveFullscreen, LOCTEXT("ExclusiveFullscreen", "Fullscreen"), false });
        Setting.Default = FFFXSettingValue::OfChoice(Borderless);
        return Setting;
    }

    FFFXSettingValue MonitorOfGameWindow()
    {
        const TOptional<FFXMonitor> Monitor = FFXMonitor::OfGameWindow();
        return FFFXSettingValue::OfChoice(Monitor ? FName(Monitor->Id) : NAME_None);
    }

    FFFXSettingDefinition MonitorSetting(TConstArrayView<FFXMonitor> Monitors)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXCoreSettings::MonitorKey;
        Setting.Page = CoreGraphicsPage;
        Setting.Section = CoreGraphicsSection;
        Setting.Order = 6;
        Setting.DisplayName = LOCTEXT("ActiveMonitor", "Active monitor");
        Setting.Kind = EFFXSettingKind::Choice;
        for (const FFXMonitor& Monitor : Monitors) Setting.Options.Add({ FName(Monitor.Id), FText::FromString(Monitor.Name) });
        // Bot: Reset leaves the window where it is.
        Setting.Default = MonitorOfGameWindow();
        return Setting;
    }

    FFFXSettingDefinition ResolutionSetting(FIntPoint Current, FIntPoint Desktop)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXCoreSettings::ResolutionKey;
        Setting.Page = CoreGraphicsPage;
        Setting.Section = CoreGraphicsSection;
        Setting.Order = 7;
        Setting.DisplayName = LOCTEXT("Resolution", "Resolution");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.AvailableWhen = { FFXCoreSettings::DisplayModeKey, { Windowed } };

        TArray<FIntPoint> Sizes;
        UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes);
        Sizes.AddUnique(Current);
        Sizes.AddUnique(Desktop);
        Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
        for (const FIntPoint& Size : Sizes)
        {
            const FName Id = ResolutionId(Size);
            Setting.Options.Add({ Id, FText::FromName(Id) });
        }
        Setting.Default = FFFXSettingValue::OfChoice(ResolutionId(Desktop));
        return Setting;
    }

    FFFXSettingDefinition FrameCapSetting(float Current)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXCoreSettings::FrameCapKey;
        Setting.Page = CoreGraphicsPage;
        Setting.Section = CoreGraphicsSection;
        Setting.Order = 4;
        Setting.DisplayName = LOCTEXT("FrameCap", "Frame rate limit");
        Setting.Kind = EFFXSettingKind::Choice;

        TArray<float> Caps = FrameCaps;
        if (!Caps.ContainsByPredicate([&Current](float Each) { return FrameCapId(Each) == FrameCapId(Current); })) Caps.Add(Current);
        Caps.Sort([](float A, float B) { return B <= 0.0f || (A > 0.0f && A < B); });
        for (const float Cap : Caps) Setting.Options.Add({ FrameCapId(Cap), FrameCapLabel(Cap) });
        Setting.Default = FFFXSettingValue::OfChoice(FrameCapId(UFFXGameUserSettings::DefaultFrameRateLimit));
        return Setting;
    }

    FFFXSettingDefinition QualitySetting(bool bCurrentIsCustom)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = FFXCoreSettings::QualityKey;
        Setting.Page = CoreGraphicsPage;
        Setting.Section = CoreGraphicsSection;
        Setting.Order = 0;
        Setting.DisplayName = LOCTEXT("Quality", "Graphics quality");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Options =
        {
            { QualityLevels[0], LOCTEXT("Low", "Low") },
            { QualityLevels[1], LOCTEXT("Medium", "Medium") },
            { QualityLevels[2], LOCTEXT("High", "High") },
            { QualityLevels[3], LOCTEXT("Epic", "Epic") },
            { QualityLevels[4], LOCTEXT("Cinematic", "Cinematic") },
        };
        if (bCurrentIsCustom) Setting.Options.Add({ CustomQuality, LOCTEXT("Custom", "Custom"), false });
        Setting.Default = FFFXSettingValue::OfChoice(QualityLevels[EpicQuality]);
        return Setting;
    }
}

FName FFXCoreSettings::GetOwner() const
{
    return UFFXSettingsSubsystem::CoreOwner;
}

TArray<FFFXSettingDefinition> FFXCoreSettings::GetSettings() const
{
    TArray<FFFXSettingDefinition> Settings =
    {
        DisplayModeSetting(UserSettings.GetFullscreenMode() == EWindowMode::Fullscreen),
        ResolutionSetting(UserSettings.GetScreenResolution(), UserSettings.GetDesktopResolution()),
        FrameCapSetting(UserSettings.GetFrameRateLimit()),
        QualitySetting(UserSettings.GetOverallScalabilityLevel() == INDEX_NONE),
    };
    const TArray<FFXMonitor> Monitors = FFXMonitor::LeftToRight();
    if (Monitors.Num() > 1) Settings.Add(MonitorSetting(Monitors));
    return Settings;
}

bool FFXCoreSettings::Has(FName Key) const
{
    return Key == DisplayModeKey || Key == MonitorKey || Key == ResolutionKey || Key == FrameCapKey || Key == QualityKey;
}

FFFXSettingValue FFXCoreSettings::GetValue(FName Key) const
{
    if (Key == DisplayModeKey)
    {
        switch (UserSettings.GetFullscreenMode())
        {
        case EWindowMode::Windowed: return FFFXSettingValue::OfChoice(Windowed);
        case EWindowMode::Fullscreen: return FFFXSettingValue::OfChoice(ExclusiveFullscreen);
        default: return FFFXSettingValue::OfChoice(Borderless);
        }
    }
    if (Key == MonitorKey) return MonitorOfGameWindow();
    if (Key == ResolutionKey) return FFFXSettingValue::OfChoice(ResolutionId(UserSettings.GetScreenResolution()));
    if (Key == FrameCapKey) return FFFXSettingValue::OfChoice(FrameCapId(UserSettings.GetFrameRateLimit()));

    const int32 Level = UserSettings.GetOverallScalabilityLevel();
    return FFFXSettingValue::OfChoice(QualityLevels.IsValidIndex(Level) ? QualityLevels[Level] : CustomQuality);
}

void FFXCoreSettings::SetValue(FName Key, const FFFXSettingValue& Value)
{
    if (Key == DisplayModeKey)
    {
        UserSettings.SetFullscreenMode(Value.Choice == Windowed ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
    }
    else if (Key == MonitorKey)
    {
        UserSettings.MoveToMonitor(Value.Choice.ToString());
    }
    else if (Key == ResolutionKey)
    {
        UserSettings.SetScreenResolution(ResolutionOf(Value.Choice).GetValue());
    }
    else if (Key == FrameCapKey)
    {
        UserSettings.SetFrameRateLimit(FrameCapOf(Value.Choice));
    }
    else
    {
        UserSettings.SetOverallScalabilityLevel(QualityLevels.IndexOfByKey(Value.Choice));
    }
}

void FFXCoreSettings::Apply()
{
    UserSettings.ApplyAndSave();
}

#undef LOCTEXT_NAMESPACE
