#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Editor.h"
#include "Editor/EditorPerformanceSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "PlayInEditorDataTypes.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Widgets/SWindow.h"

// Bot: The console command ffx-game-harness starts its play session with, so every run renders the same size however
// the editor's panels are laid out. The window is our own because the one PIE makes for itself draws a title bar taller
// than it reserves at some DPI scales, leaving a viewport a few pixels off; an OS border makes the client area exact.
namespace FFXGameHarnessPlayCommand
{
    static constexpr int32 ViewportWidth  = 2560;
    static constexpr int32 ViewportHeight = 1440;

    static void PlayInWindow()
    {
        // Bot: The harness's editor is never the foreground app, so its background throttle would falsify all timing. In memory only.
        GetMutableDefault<UEditorPerformanceSettings>()->bThrottleCPUWhenNotForeground = false;

        TSharedRef<SWindow> Window = SNew(SWindow)
            // Bot: ffx-game-harness's capture finds the window by this title's " Preview [NetMode: ", which PIE's own windows have too.
            .Title(FText::FromString(TEXT("FinalFantasyX Preview [NetMode: Standalone]")))
            .ClientSize(FVector2D(ViewportWidth, ViewportHeight))
            .AutoCenter(EAutoCenter::PrimaryWorkArea)
            .UseOSWindowBorder(true)
            .SupportsMaximize(false)
            .SizingRule(ESizingRule::FixedSize)
            .AdjustInitialSizeAndPositionForDPIScale(false);
        FSlateApplication::Get().AddWindow(Window);

        ULevelEditorPlaySettings* Settings = NewObject<ULevelEditorPlaySettings>();
        Settings->NewWindowWidth  = ViewportWidth;
        Settings->NewWindowHeight = ViewportHeight;

        FRequestPlaySessionParams Params;
        Params.EditorPlaySettings = Settings;
        Params.CustomPIEWindow    = Window;
        GEditor->RequestPlaySession(Params);
    }

    static FAutoConsoleCommand Command(
        TEXT("ffx.Harness.PlayInWindow"),
        TEXT("Starts play-in-editor in its own window with a 2560x1440 viewport."),
        FConsoleCommandDelegate::CreateStatic(&PlayInWindow));
}

#endif
