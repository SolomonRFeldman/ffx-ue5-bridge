#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class FFXBridgeModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;

#if WITH_EDITOR
private:
    TUniquePtr<class FFXLevelExtractClient> LevelExtractClient;
#endif
};
