#include "FFXBridgeModule.h"

#if WITH_EDITOR
#include "LevelExtract/FFXLevelExtractClient.h"
#include "LevelExtract/FFXLevelProxyToolbar.h"
#include "Replacement/FFXReplacementActions.h"
#endif

#define LOCTEXT_NAMESPACE "FFXBridgeModule"

void FFXBridgeModule::StartupModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module loaded"));

#if WITH_EDITOR
    LevelExtractClient = MakeUnique<FFXLevelExtractClient>();
    FFXLevelProxyToolbar::Register(*LevelExtractClient);
    FFXReplacementActions::Register();
#endif
}

void FFXBridgeModule::ShutdownModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module unloaded"));

#if WITH_EDITOR
    FFXReplacementActions::Unregister();
    FFXLevelProxyToolbar::Unregister();
    LevelExtractClient.Reset();
#endif
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FFXBridgeModule, FFXBridge)
