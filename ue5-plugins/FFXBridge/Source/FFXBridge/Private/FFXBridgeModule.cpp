#include "FFXBridgeModule.h"

#define LOCTEXT_NAMESPACE "FFXBridgeModule"

void FFXBridgeModule::StartupModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module loaded"));
}

void FFXBridgeModule::ShutdownModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module unloaded"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FFXBridgeModule, FFXBridge)
