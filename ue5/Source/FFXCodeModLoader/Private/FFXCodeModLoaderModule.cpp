#include "CodeModLoader.h"
#include "Logs/FFXLogFile.h"
#include "HAL/PlatformProcess.h"
#include "InstalledModPlugins.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Paths.h"
#include "Mods/FFXModLoadOrder.h"
#include "Modules/ModuleManager.h"

#if IS_MONOLITHIC && PLATFORM_WINDOWS && !WITH_EDITOR

namespace
{
    const FFFXLogFile& ModLog()
    {
        static const FFFXLogFile Log(TEXT("CodeMods.log"));
        return Log;
    }

    FString CodeModsDirectory()
    {
        return FPaths::Combine(FPlatformProcess::BaseDir(), FString(FPlatformProcess::ExecutableName()) + TEXT(".CodeMods"));
    }

    // Bot: The last phase before the plugin manager settles which plugins are on; no module has loaded yet.
    const FDelayedAutoRegisterHelper AddInstalledMods(EDelayedRegisterRunPhase::IniSystemReady, []
    {
        FInstalledModPlugins(FFXModLoadOrder::Read(), CodeModsDirectory(), ModLog()).AddToPluginManager();
    });
}

#endif

/** Bot: Starts the loader in the first phase whose project modules load with the plugin list already read, ahead of any mod module of that phase. */
class FFFXCodeModLoaderModule : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
#if IS_MONOLITHIC && PLATFORM_WINDOWS && !WITH_EDITOR
        FCodeModLoader(CodeModsDirectory(), ModLog()).LoadMods();
#endif
    }
};

IMPLEMENT_MODULE(FFFXCodeModLoaderModule, FFXCodeModLoader)
