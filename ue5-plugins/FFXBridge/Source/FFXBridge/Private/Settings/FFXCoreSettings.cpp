#include "Settings/FFXCoreSettings.h"

#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Settings/FFXSettingsSubsystem.h"

#define LOCTEXT_NAMESPACE "FFXCoreSettings"

const FName UFFXCoreSettings::DisplayModeKey(TEXT("core.display.mode"));
const FName UFFXCoreSettings::ResolutionKey(TEXT("core.display.resolution"));
const FName UFFXCoreSettings::FrameCapKey(TEXT("core.display.frame_cap"));
const FName UFFXCoreSettings::QualityKey(TEXT("core.graphics.quality"));

namespace
{
    const FName DisplayPage(TEXT("display"));
    const FName GraphicsPage(TEXT("graphics"));

    // Bot: Every cap is at least FFX's own 30 per second: the frame clock releases at most one FFX tick per UE5 frame.
    const TArray<TPair<FName, float>> FrameCaps =
    {
        { TEXT("30"), 30.0f },
        { TEXT("60"), 60.0f },
        { TEXT("120"), 120.0f },
        { TEXT("144"), 144.0f },
        { TEXT("unlimited"), 0.0f },
    };

    // Bot: No exclusive fullscreen: it flickers on switching away and gains nothing over borderless under DX12.
    const FName Borderless(TEXT("borderless"));
    const FName Windowed(TEXT("windowed"));

    // Bot: UE5's overall scalability levels, 0 to 4.
    const TArray<FName> QualityLevels = { TEXT("low"), TEXT("medium"), TEXT("high"), TEXT("epic"), TEXT("cinematic") };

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

    // Bot: Display settings default to what UE5 starts with, since UE5 restores its last applied mode and size itself.
    FFFXSettingDefinition DisplayModeSetting(EWindowMode::Type Current)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = UFFXCoreSettings::DisplayModeKey;
        Setting.Page = DisplayPage;
        Setting.Order = 0;
        Setting.DisplayName = LOCTEXT("DisplayMode", "Display mode");
        Setting.Description = LOCTEXT("DisplayModeDesc", "Borderless fills the screen at the desktop's resolution; windowed uses the resolution below.");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Applies = EFFXSettingApplies::OnApply;
        Setting.Options =
        {
            { Borderless, LOCTEXT("Borderless", "Borderless") },
            { Windowed, LOCTEXT("Windowed", "Windowed") },
        };
        Setting.Default = FFFXSettingValue::OfChoice(Current == EWindowMode::Windowed ? Windowed : Borderless);
        return Setting;
    }

    FFFXSettingDefinition ResolutionSetting(FIntPoint Current)
    {
        FFFXSettingDefinition Setting;
        Setting.Key = UFFXCoreSettings::ResolutionKey;
        Setting.Page = DisplayPage;
        Setting.Order = 1;
        Setting.DisplayName = LOCTEXT("Resolution", "Resolution");
        Setting.Description = LOCTEXT("ResolutionDesc", "The window's size; FFX follows it.");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Applies = EFFXSettingApplies::OnApply;
        Setting.AvailableWhen = { UFFXCoreSettings::DisplayModeKey, { Windowed } };

        TArray<FIntPoint> Sizes;
        UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes);
        Sizes.AddUnique(Current);
        Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
        for (const FIntPoint& Size : Sizes)
        {
            const FName Id = ResolutionId(Size);
            Setting.Options.Add({ Id, FText::FromName(Id) });
        }
        Setting.Default = FFFXSettingValue::OfChoice(ResolutionId(Current));
        return Setting;
    }

    FFFXSettingDefinition FrameCapSetting()
    {
        FFFXSettingDefinition Setting;
        Setting.Key = UFFXCoreSettings::FrameCapKey;
        Setting.Page = DisplayPage;
        Setting.Order = 2;
        Setting.DisplayName = LOCTEXT("FrameCap", "Frame rate limit");
        Setting.Description = LOCTEXT("FrameCapDesc", "The most frames UE5 draws per second. FFX itself always runs at 30.");
        Setting.Kind = EFFXSettingKind::Choice;
        for (const TPair<FName, float>& Cap : FrameCaps)
        {
            const FText Label = Cap.Value > 0.0f ? FText::AsNumber(Cap.Value) : LOCTEXT("Unlimited", "Unlimited");
            Setting.Options.Add({ Cap.Key, Label });
        }
        Setting.Default = FFFXSettingValue::OfChoice(TEXT("60"));
        return Setting;
    }

    FFFXSettingDefinition QualitySetting()
    {
        FFFXSettingDefinition Setting;
        Setting.Key = UFFXCoreSettings::QualityKey;
        Setting.Page = GraphicsPage;
        Setting.Order = 0;
        Setting.DisplayName = LOCTEXT("Quality", "Graphics quality");
        Setting.Description = LOCTEXT("QualityDesc", "UE5's overall scalability: shadows, effects, view distance and the rest together.");
        Setting.Kind = EFFXSettingKind::Choice;
        Setting.Options =
        {
            { QualityLevels[0], LOCTEXT("Low", "Low") },
            { QualityLevels[1], LOCTEXT("Medium", "Medium") },
            { QualityLevels[2], LOCTEXT("High", "High") },
            { QualityLevels[3], LOCTEXT("Epic", "Epic") },
            { QualityLevels[4], LOCTEXT("Cinematic", "Cinematic") },
        };
        Setting.Default = FFFXSettingValue::OfChoice(TEXT("epic"));
        return Setting;
    }

    UGameUserSettings* GameUserSettings()
    {
        UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
        if (!UserSettings) UE_LOG(LogTemp, Error, TEXT("FFXBridge: UE5 has no game user settings; Core's settings can't apply."));
        return UserSettings;
    }
}

void UFFXCoreSettings::Register(UFFXSettingsSubsystem& Registry)
{
    const UGameUserSettings* UserSettings = GameUserSettings();
    if (!UserSettings) return;

    const bool bRegistered = Registry.RegisterSetting(UFFXSettingsSubsystem::CoreOwner, DisplayModeSetting(UserSettings->GetFullscreenMode()))
        && Registry.RegisterSetting(UFFXSettingsSubsystem::CoreOwner, ResolutionSetting(UserSettings->GetScreenResolution()))
        && Registry.RegisterSetting(UFFXSettingsSubsystem::CoreOwner, FrameCapSetting())
        && Registry.RegisterSetting(UFFXSettingsSubsystem::CoreOwner, QualitySetting());
    if (!bRegistered) return;

    Registry.OnSettingChanged.AddDynamic(this, &UFFXCoreSettings::Apply);

    Apply(FrameCapKey);
    Apply(QualityKey);
}

void UFFXCoreSettings::Apply(FName Key)
{
    if (Key == DisplayModeKey || Key == ResolutionKey) ApplyDisplay();
    else if (Key == FrameCapKey) ApplyFrameCap(Settings().GetChoice(Key));
    else if (Key == QualityKey) ApplyQuality(Settings().GetChoice(Key));
}

void UFFXCoreSettings::ApplyDisplay() const
{
    // Bot: In the editor the play window is the editor's.
    UGameUserSettings* UserSettings = GameUserSettings();
    if (GIsEditor || !UserSettings) return;

    const bool bWindowed = Settings().GetChoice(DisplayModeKey) == Windowed;
    const TOptional<FIntPoint> Size = ResolutionOf(Settings().GetChoice(ResolutionKey));
    UserSettings->SetFullscreenMode(bWindowed ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
    UserSettings->SetScreenResolution(bWindowed && Size ? *Size : UserSettings->GetDesktopResolution());
    UserSettings->ApplyResolutionSettings(false);
    UserSettings->SaveSettings();
}

void UFFXCoreSettings::ApplyFrameCap(FName Choice) const
{
    UGameUserSettings* UserSettings = GameUserSettings();
    const TPair<FName, float>* Cap = FrameCaps.FindByPredicate([Choice](const TPair<FName, float>& Each) { return Each.Key == Choice; });
    if (!UserSettings || !Cap) return;

    UserSettings->SetFrameRateLimit(Cap->Value);
    UserSettings->ApplyNonResolutionSettings();
    UserSettings->SaveSettings();
}

void UFFXCoreSettings::ApplyQuality(FName Choice) const
{
    UGameUserSettings* UserSettings = GameUserSettings();
    const int32 Level = QualityLevels.IndexOfByKey(Choice);
    if (!UserSettings || Level == INDEX_NONE) return;

    UserSettings->SetOverallScalabilityLevel(Level);
    UserSettings->ApplyNonResolutionSettings();
    UserSettings->SaveSettings();
}

UFFXSettingsSubsystem& UFFXCoreSettings::Settings() const
{
    return *CastChecked<UFFXSettingsSubsystem>(GetOuter());
}

#undef LOCTEXT_NAMESPACE
