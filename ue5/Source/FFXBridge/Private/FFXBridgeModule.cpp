#include "FFXBridgeModule.h"

#include "Channels/FFXChannelLog.h"

#if WITH_EDITOR
#include "CharacterSource/FFXSourceCatalogTab.h"
#include "CharacterSource/FFXSourceDumpButton.h"
#include "CharacterSource/FFXSourceLibrary.h"
#include "CharacterSource/FFXSourceMeshActions.h"
#include "CharacterSource/FFXSourceRigs.h"
#include "EffectCatalog/FFXEffectCatalogTab.h"
#include "LevelExtract/FFXLevelExtractClient.h"
#include "LevelExtract/FFXLevelProxyToolbar.h"
#include "Levels/FFXNewRoomLevelCommand.h"
#include "Levels/FFXRoomReplacementSummary.h"
#include "Levels/FFXRoomPreviewTab.h"
#include "Levels/FFXRoomReplacementActions.h"
#include "StandIns/FFXStandInSummary.h"
#endif

#define LOCTEXT_NAMESPACE "FFXBridgeModule"

void FFXBridgeModule::StartupModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module loaded"));
    // Bot: Opened here, so that a run with no errors leaves none of the last one's.
    FFXChannelLog::Get();

#if WITH_EDITOR
    LevelExtractClient = MakeUnique<FFXLevelExtractClient>();
    FFXLevelProxyToolbar::Register(*LevelExtractClient);
    FFXRoomReplacementSummary::Register();
    FFXStandInSummary::Register();
    FFXRoomReplacementActions::Register();
    FFXSourceRigs::Register();
    FFXSourceLibrary::Register();
    FFXSourceMeshActions::Register();
    FFXSourceDumpButton::Register();
    FFXSourceCatalogTab::Register();
    FFXEffectCatalogTab::Register();
    FFXRoomPreviewTab::Register();
    FFXNewRoomLevelCommand::Register();
#endif
}

void FFXBridgeModule::ShutdownModule()
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Module unloaded"));

#if WITH_EDITOR
    FFXNewRoomLevelCommand::Unregister();
    FFXRoomPreviewTab::Unregister();
    FFXEffectCatalogTab::Unregister();
    FFXSourceCatalogTab::Unregister();
    FFXSourceDumpButton::Unregister();
    FFXSourceMeshActions::Unregister();
    FFXSourceLibrary::Unregister();
    FFXSourceRigs::Unregister();
    FFXRoomReplacementActions::Unregister();
    FFXStandInSummary::Unregister();
    FFXRoomReplacementSummary::Unregister();
    FFXLevelProxyToolbar::Unregister();
    LevelExtractClient.Reset();
#endif
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FFXBridgeModule, FFXBridge)
