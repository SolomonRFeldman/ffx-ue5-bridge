#include "FFXBlendFrameShaders.h"
#include "FFXDisplayInverseShaders.h"
#include "FFXScreenCoverShaders.h"
#include "FFXEffectShaders.h"
#include "FFXExposureMaskShaders.h"
#include "FFXLayerCompositeShaders.h"

#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

IMPLEMENT_GLOBAL_SHADER(FFFXEffectVS, "/FFXBridge/FFXEffect.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FFFXEffectPS, "/FFXBridge/FFXEffect.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FFFXExposureMaskPS, "/FFXBridge/FFXExposureMask.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FFFXBlendFramePS, "/FFXBridge/FFXBlendFrame.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FFFXScreenCoverPS, "/FFXBridge/FFXScreenCover.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FFFXLayerCompositePS, "/FFXBridge/FFXLayerComposite.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FFFXEngineLUTCS, "/FFXBridge/FFXDisplayInverse.usf", "BuildLUTCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FFFXDisplayInverseCS, "/FFXBridge/FFXDisplayInverse.usf", "SolveCS", SF_Compute);

// Bot: Maps the virtual shader path the IMPLEMENT_GLOBAL_SHADER calls above refer to. It has to happen
// in this module, at PostConfigInit, because the mapping must exist before shaders are compiled.
class FFFXBridgeShadersModule : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("FFXBridge")))
        {
            AddShaderSourceDirectoryMapping(
                TEXT("/FFXBridge"), FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders")));
        }
    }
};

IMPLEMENT_MODULE(FFFXBridgeShadersModule, FFXBridgeShaders)
