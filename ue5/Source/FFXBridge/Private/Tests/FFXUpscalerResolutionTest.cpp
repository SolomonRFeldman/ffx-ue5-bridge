#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"
#include "Settings/FFXGameUserSettings.h"

// Bot: UE5 renders at the chosen quality's share of the window, whichever upscaler is on and however it got there.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXUpscalerResolutionTest, "FFXBridge.Settings.UpscalerResolution",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFFXUpscalerResolutionTest::RunTest(const FString& Parameters)
{
    UFFXGameUserSettings* Settings = UFFXGameUserSettings::GetFFXGameUserSettings();
    if (!TestNotNull(TEXT("FFX's game user settings"), Settings)) return false;
    if (!TestTrue(TEXT("FSR can run"), UFFXGameUserSettings::IsFsrSupported())) return false;

    const EFFXUpscaler SavedUpscaler = Settings->GetUpscaler();
    const EFFXUpscalerQuality SavedQuality = Settings->GetUpscalerQuality();
    const IConsoleVariable* ScreenPercentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));

    // Bot: FSR's own Balanced is 1/1.7, 58.8%.
    constexpr float PresetTolerance = 1.0f;
    const auto ExpectApplied = [&](EFFXUpscaler Upscaler, EFFXUpscalerQuality Quality)
    {
        Settings->SetUpscaler(Upscaler);
        Settings->SetUpscalerQuality(Quality);
        // Bot: Applied twice, as any other setting's change applies the upscaler again.
        for (int32 Apply = 0; Apply < 2; ++Apply)
        {
            Settings->ApplyNonResolutionSettings();
            const FString What = FString::Printf(TEXT("%s quality %d, apply %d"),
                Upscaler == EFFXUpscaler::Fsr ? TEXT("FSR") : TEXT("TSR"), static_cast<int32>(Quality), Apply + 1);
            TestEqual(What, ScreenPercentage->GetFloat(), UFFXGameUserSettings::ScreenPercentageOf(Quality), PresetTolerance);
        }
    };

    const EFFXUpscalerQuality EveryQuality[] = { EFFXUpscalerQuality::Native, EFFXUpscalerQuality::Quality, EFFXUpscalerQuality::Balanced,
        EFFXUpscalerQuality::Performance, EFFXUpscalerQuality::UltraPerformance };
    for (const EFFXUpscaler Upscaler : { EFFXUpscaler::Tsr, EFFXUpscaler::Fsr, EFFXUpscaler::Tsr })
    {
        for (const EFFXUpscalerQuality Quality : EveryQuality) ExpectApplied(Upscaler, Quality);
    }

    Settings->SetUpscaler(SavedUpscaler);
    Settings->SetUpscalerQuality(SavedQuality);
    Settings->ApplyNonResolutionSettings();
    return true;
}

#endif
