#include "Settings/FFXGameUserSettings.h"

#include "DLSSLibrary.h"
#include "Engine/Engine.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"

namespace
{
    const FName DlssModule(TEXT("DLSS"));
}

UFFXGameUserSettings* UFFXGameUserSettings::GetFFXGameUserSettings()
{
    UFFXGameUserSettings* Settings = GEngine ? Cast<UFFXGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
    if (!Settings)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: UE5's game user settings aren't FFX's; the project's DefaultEngine.ini needs ")
            TEXT("GameUserSettingsClassName=/Script/FFXBridge.FFXGameUserSettings under [/Script/Engine.Engine]."));
    }
    return Settings;
}

bool UFFXGameUserSettings::IsDlssSupported()
{
    return FModuleManager::Get().IsModuleLoaded(DlssModule) && UDLSSLibrary::IsDLSSSupported();
}

float UFFXGameUserSettings::ScreenPercentageOf(EFFXUpscalerQuality Quality)
{
    switch (Quality)
    {
    case EFFXUpscalerQuality::Native: return 100.0f;
    case EFFXUpscalerQuality::Quality: return 66.7f;
    case EFFXUpscalerQuality::Balanced: return 58.0f;
    case EFFXUpscalerQuality::Performance: return 50.0f;
    case EFFXUpscalerQuality::UltraPerformance: return 33.3f;
    }
    return 100.0f;
}

EFFXUpscaler UFFXGameUserSettings::GetUpscaler() const
{
    return Upscaler == EFFXUpscaler::Dlss && !IsDlssSupported() ? EFFXUpscaler::Tsr : Upscaler;
}

void UFFXGameUserSettings::ApplyAndSave()
{
    if (!GIsEditor)
    {
        ApplySettings(true);
        return;
    }
    ApplyNonResolutionSettings();
    SaveSettings();
}

void UFFXGameUserSettings::SetToDefaults()
{
    Super::SetToDefaults();
    FrameRateLimit = DefaultFrameRateLimit;
    Upscaler = EFFXUpscaler::Dlss;
    UpscalerQuality = DefaultUpscalerQuality;
}

int32 UFFXGameUserSettings::GetOverallScalabilityLevel() const
{
    // Bot: UE5 counts the resolution scale toward the overall level, but the upscaler quality sets it, so it's left out.
    Scalability::FQualityLevels Levels = ScalabilityQuality;
    Scalability::FQualityLevels Uniform;
    Uniform.SetFromSingleQualityLevel(Levels.ViewDistanceQuality);
    Levels.ResolutionQuality = Uniform.ResolutionQuality;
    return Levels.GetSingleQualityLevel();
}

void UFFXGameUserSettings::ApplyNonResolutionSettings()
{
    // Bot: Before the scalability groups apply, since setting the overall quality level also resets their resolution scale.
    SetResolutionScaleValueEx(ScreenPercentageOf(UpscalerQuality));
    Super::ApplyNonResolutionSettings();
    ApplyUpscaler();
}

void UFFXGameUserSettings::ApplyUpscaler()
{
    if (!FModuleManager::Get().IsModuleLoaded(DlssModule))
    {
        // Bot: A standalone game applies these settings as its engine starts, before it loads the DLSS module.
        if (!UpscalerWaitHandle.IsValid())
        {
            UpscalerWaitHandle = FCoreDelegates::OnFEngineLoopInitComplete.AddUObject(this, &UFFXGameUserSettings::ApplyUpscaler);
        }
        return;
    }
    FCoreDelegates::OnFEngineLoopInitComplete.Remove(UpscalerWaitHandle);
    UpscalerWaitHandle.Reset();

    if (Upscaler == EFFXUpscaler::Dlss && !UDLSSLibrary::IsDLSSSupported() && !bWarnedDlssUnsupported)
    {
        bWarnedDlssUnsupported = true;
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: DLSS was chosen but isn't supported here (%s); TSR upscales."),
            *UEnum::GetValueAsString(UDLSSLibrary::QueryDLSSSupport()));
    }
    UDLSSLibrary::EnableDLSS(GetUpscaler() == EFFXUpscaler::Dlss);
}
