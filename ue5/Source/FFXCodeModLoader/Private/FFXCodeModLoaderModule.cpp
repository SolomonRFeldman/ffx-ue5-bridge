#include "CodeModLoader.h"
#include "CodeModLog.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Mods/FFXModLoadOrder.h"
#include "Modules/ModuleManager.h"

/** Bot: Starts the loader in the first phase whose project modules load with the plugin list already read, ahead of any mod module of that phase. */
class FFFXCodeModLoaderModule : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
#if IS_MONOLITHIC && PLATFORM_WINDOWS && !WITH_EDITOR
        const FCodeModLog Log;
        const FString CodeModsDirectory = FPaths::Combine(FPlatformProcess::BaseDir(), FString(FPlatformProcess::ExecutableName()) + TEXT(".CodeMods"));
        FCodeModLoader(CodeModsDirectory, FFXModLoadOrder::Read(), Log).LoadListedMods();
#endif
    }
};

IMPLEMENT_MODULE(FFFXCodeModLoaderModule, FFXCodeModLoader)
