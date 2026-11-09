#include "FFXBridgeModule.h"


#if WITH_EDITOR
#include "CharacterSource/FFXSourceCatalogTab.h"
#include "CharacterSource/FFXSourceDumpButton.h"
#include "CharacterSource/FFXSourceLibrary.h"
#include "CharacterSource/FFXSourceMeshActions.h"
#include "CharacterSource/FFXSourceRigs.h"
#include "EffectCatalog/FFXEffectCatalogTab.h"
#include "LevelExtract/FFXLevelExtractClient.h"
#include "LevelExtract/FFXLevelProxyToolbar.h"
#include "Replacement/FFXFieldEffectReplacementActions.h"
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
    FFXFieldEffectReplacementActions::Register();
    FFXSourceRigs::Register();
    FFXSourceLibrary::Register();
    FFXSourceMeshActions::Register();
    FFXSourceDumpButton::Register();
    FFXSourceCatalogTab::Register();
    FFXEffectCatalogTab::Register();
#endif
}

void FFXBridgeModule::ShutdownModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module unloaded"));

#if WITH_EDITOR
    FFXEffectCatalogTab::Unregister();
    FFXSourceCatalogTab::Unregister();
    FFXSourceDumpButton::Unregister();
    FFXSourceMeshActions::Unregister();
    FFXSourceLibrary::Unregister();
    FFXSourceRigs::Unregister();
    FFXFieldEffectReplacementActions::Unregister();
    FFXReplacementActions::Unregister();
    FFXLevelProxyToolbar::Unregister();
    LevelExtractClient.Reset();
#endif
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FFXBridgeModule, FFXBridge)
