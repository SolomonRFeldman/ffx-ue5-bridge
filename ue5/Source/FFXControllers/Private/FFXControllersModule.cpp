#include "FFXControllerDevice.h"
#include "FFXControllersLog.h"
#include "IInputDeviceModule.h"

DEFINE_LOG_CATEGORY(LogFFXControllers);

class FFXControllersModule : public IInputDeviceModule
{
public:
    virtual void ShutdownModule() override
    {
        IModularFeatures::Get().UnregisterModularFeature(GetModularFeatureName(), this);
    }

    virtual TSharedPtr<IInputDevice> CreateInputDevice(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler) override
    {
        TUniquePtr<FFXSdlControllers> Controllers = FFXSdlControllers::Start();
        return Controllers ? MakeShared<FFXControllerDevice>(InMessageHandler, MoveTemp(Controllers)) : TSharedPtr<FFXControllerDevice>();
    }
};

IMPLEMENT_MODULE(FFXControllersModule, FFXControllers)
