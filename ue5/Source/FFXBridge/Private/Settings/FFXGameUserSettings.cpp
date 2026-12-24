#include "Settings/FFXGameUserSettings.h"

#include "Display/FFXMonitor.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "UnrealEngine.h"

namespace
{
    const FName FsrModule(TEXT("FFXFSRTemporalUpscaling"));
    const TCHAR* const FsrEnabledVariable = TEXT("r.FidelityFX.FSR.Enabled");
    const TCHAR* const FsrQualityModeVariable = TEXT("r.FidelityFX.FSR.QualityMode");

    void SetVariable(const TCHAR* Name, int32 Value)
    {
        if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            Variable->Set(Value, ECVF_SetByGameSetting);
        }
    }

    // Bot: r.FidelityFX.FSR.QualityMode's values.
    int32 FsrQualityModeOf(EFFXUpscalerQuality Quality)
    {
        switch (Quality)
        {
        case EFFXUpscalerQuality::Native: return 0;
        case EFFXUpscalerQuality::Quality: return 1;
        case EFFXUpscalerQuality::Balanced: return 2;
        case EFFXUpscalerQuality::Performance: return 3;
        case EFFXUpscalerQuality::UltraPerformance: return 4;
        }
        return 1;
    }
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

bool UFFXGameUserSettings::IsFsrSupported()
{
    return FModuleManager::Get().IsModuleLoaded(FsrModule) && GDynamicRHI && RHIGetInterfaceType() == ERHIInterfaceType::D3D12;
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
    return Upscaler == EFFXUpscaler::Fsr && IsFsrSupported() ? EFFXUpscaler::Fsr : EFFXUpscaler::Tsr;
}

int32 UFFXGameUserSettings::GetVolume(EFFXVolume Volume) const
{
    return const_cast<UFFXGameUserSettings*>(this)->VolumeOf(Volume);
}

void UFFXGameUserSettings::SetVolume(EFFXVolume Volume, int32 Percent)
{
    VolumeOf(Volume) = FMath::Clamp(Percent, 0, FullVolume);
}

int32& UFFXGameUserSettings::VolumeOf(EFFXVolume Volume)
{
    switch (Volume)
    {
    case EFFXVolume::Music: return MusicVolume;
    case EFFXVolume::Voice: return VoiceVolume;
    case EFFXVolume::Sfx: return SfxVolume;
    default: return MasterVolume;
    }
}

void UFFXGameUserSettings::SetFFXKeyBinding(int32 Slot, int32 Code, int32 DefaultCode)
{
    if (Code == DefaultCode) FFXKeyBindings.Remove(Slot);
    else FFXKeyBindings.Add(Slot, Code);
}

void UFFXGameUserSettings::ApplyAndSave()
{
    if (!GIsEditor)
    {
        SaveMonitor();
        ApplySettings(true);
        return;
    }
    ApplyNonResolutionSettings();
    SaveSettings();
}

void UFFXGameUserSettings::SaveMonitor()
{
    // Bot: UE5 puts the window on the saved monitor whenever it applies, so without a move the saved one follows a dragged window.
    const TOptional<FFXMonitor> Monitor = MonitorToMoveTo ? FFXMonitor::Find(*MonitorToMoveTo) : FFXMonitor::OfGameWindow();
    if (Monitor) SetDisplayProperties(Monitor->Id, Monitor->Index);

    // Bot: UE5 skips a move to the monitor it last used, though the window may have been dragged off it since.
    if (MonitorToMoveTo) GSystemResolution.ForceRefresh();
    MonitorToMoveTo.Reset();
}

void UFFXGameUserSettings::SetToDefaults()
{
    Super::SetToDefaults();
    FrameRateLimit = DefaultFrameRateLimit;
    Upscaler = EFFXUpscaler::Fsr;
    UpscalerQuality = DefaultUpscalerQuality;
    MasterVolume = MusicVolume = VoiceVolume = SfxVolume = FullVolume;
    FFXKeyBindings.Reset();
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
    if (!FModuleManager::Get().IsModuleLoaded(FsrModule) && !GIsRunning)
    {
        // Bot: A standalone game applies these settings as its engine starts, before it may have loaded FSR's module.
        if (!UpscalerWaitHandle.IsValid())
        {
            UpscalerWaitHandle = FCoreDelegates::OnFEngineLoopInitComplete.AddUObject(this, &UFFXGameUserSettings::ApplyUpscaler);
        }
        return;
    }
    FCoreDelegates::OnFEngineLoopInitComplete.Remove(UpscalerWaitHandle);
    UpscalerWaitHandle.Reset();

    if (Upscaler == EFFXUpscaler::Fsr && !IsFsrSupported() && !bWarnedFsrUnsupported)
    {
        bWarnedFsrUnsupported = true;
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: FSR was chosen but can't run here (it needs the FSR plugin and D3D12); TSR upscales."));
    }

    SetVariable(FsrEnabledVariable, GetUpscaler() == EFFXUpscaler::Fsr ? 1 : 0);
    SetVariable(FsrQualityModeVariable, FsrQualityModeOf(UpscalerQuality));

    if (GetUpscaler() == EFFXUpscaler::Tsr)
    {
        // Bot: FSR's plugin writes the screen percentage at this priority, also as it turns off, so UE5's own scalability write is lost.
        IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))->Set(ScreenPercentageOf(UpscalerQuality), ECVF_SetByCode);
    }
}
