#include "FFXRealizedMeshDetails.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"

namespace
{
    const FName PropertyEditorName(TEXT("PropertyEditor"));
    const FName RealizedMeshClassName(TEXT("FFXRealizedMeshComponent"));
}

class FFXBridgeEditorModule : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        FModuleManager::LoadModuleChecked<FPropertyEditorModule>(PropertyEditorName)
            .RegisterCustomClassLayout(RealizedMeshClassName, FOnGetDetailCustomizationInstance::CreateStatic(&FFXRealizedMeshDetails::Make));
    }

    virtual void ShutdownModule() override
    {
        if (FPropertyEditorModule* Properties = FModuleManager::GetModulePtr<FPropertyEditorModule>(PropertyEditorName))
        {
            Properties->UnregisterCustomClassLayout(RealizedMeshClassName);
        }
    }
};

IMPLEMENT_MODULE(FFXBridgeEditorModule, FFXBridgeEditor)
