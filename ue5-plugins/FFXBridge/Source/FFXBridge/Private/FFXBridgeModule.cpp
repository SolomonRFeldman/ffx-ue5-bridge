#include "FFXBridgeModule.h"

#include "Sync/FFXSyncTrace.h"

#if WITH_EDITOR
#include "CharacterSource/FFXSourceCatalogTab.h"
#include "CharacterSource/FFXSourceDumpButton.h"
#include "CharacterSource/FFXSourceLibrary.h"
#include "CharacterSource/FFXSourceMeshActions.h"
#include "CharacterSource/FFXSourceRigs.h"
#include "LevelExtract/FFXLevelExtractClient.h"
#include "LevelExtract/FFXLevelProxyToolbar.h"
#include "Replacement/FFXReplacementActions.h"
#endif

#define LOCTEXT_NAMESPACE "FFXBridgeModule"

void FFXBridgeModule::StartupModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module loaded"));
    FFXSyncTrace::Open();

#if WITH_EDITOR
    LevelExtractClient = MakeUnique<FFXLevelExtractClient>();
    FFXLevelProxyToolbar::Register(*LevelExtractClient);
    FFXReplacementActions::Register();
    FFXSourceRigs::Register();
    FFXSourceLibrary::Register();
    FFXSourceMeshActions::Register();
    FFXSourceDumpButton::Register();
    FFXSourceCatalogTab::Register();
#endif
}

void FFXBridgeModule::ShutdownModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module unloaded"));

#if WITH_EDITOR
    FFXSourceCatalogTab::Unregister();
    FFXSourceDumpButton::Unregister();
    FFXSourceMeshActions::Unregister();
    FFXSourceLibrary::Unregister();
    FFXSourceRigs::Unregister();
    FFXReplacementActions::Unregister();
    FFXLevelProxyToolbar::Unregister();
    LevelExtractClient.Reset();
#endif
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FFXBridgeModule, FFXBridge)
