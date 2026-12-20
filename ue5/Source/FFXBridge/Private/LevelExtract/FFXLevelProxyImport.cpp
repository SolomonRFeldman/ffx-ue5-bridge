#include "LevelExtract/FFXLevelProxyImport.h"

#if WITH_EDITOR

#include "FFXEditorNotify.h"
#include "LevelExtract/FFXLevelExtractClient.h"
#include "LevelExtract/FFXLevelPayload.h"
#include "LevelExtract/FFXLevelProxyImporter.h"

#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Misc/Paths.h"

void FFXLevelProxyImport::RequestAndImport(FFXLevelExtractClient& Client, const FString& Room)
{
    FString Folder = Room;
    int32 SlashIndex;
    if (Folder.FindLastChar(TEXT('/'), SlashIndex)) Folder = Folder.Mid(SlashIndex + 1);

    const FString ClusterPath = FString::Printf(
        TEXT("/ffx_data/gamedata/ps3data/%s/mdl/d3d11/%s.dae.phyre"), *Room, *Folder);
    const FString OutputPath = FPaths::ConvertRelativePathToFull(
        FPaths::ProjectSavedDir() / TEXT("FFXLevelExtract") / Folder + TEXT(".ffxlvl"));

    Client.Request(ClusterPath, OutputPath,
        [OutputPath, Room](FFXLevelExtractClient::EResult Result)
        {
            if (Result != FFXLevelExtractClient::EResult::Success)
            {
                FFXEditorNotify::Show(FString::Printf(TEXT("%s: %s"), *Room, FFXLevelExtractClient::ResultToString(Result)), false);
                return;
            }

            FFXLevelPayload Payload;
            FString Error;
            if (!FFXLevelPayload::Load(OutputPath, Payload, Error))
            {
                FFXEditorNotify::Show(FString::Printf(TEXT("%s: payload unreadable - %s"), *Room, *Error), false);
                return;
            }

            UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
            const FFXLevelProxyImporter::FSpawnCounts Spawned = FFXLevelProxyImporter::Spawn(World, Payload);

            FFXEditorNotify::Show(FString::Printf(TEXT("%s: imported %d proxy actor(s), %d field effect(s)"),
                                                  *Room, Spawned.Shapes, Spawned.FieldEffects),
                                  Spawned.Shapes + Spawned.FieldEffects > 0);
        });
}

FString FFXLevelProxyImport::RoomFromEditorWorld(UWorld* World)
{
    if (World == nullptr) return FString();

    // Bot: The current level first (the one new actors land in), the persistent level as fallback.
    TArray<FString, TInlineAllocator<2>> Candidates;
    if (const ULevel* Current = World->GetCurrentLevel())
    {
        Candidates.Add(Current->GetOutermost()->GetName());
    }
    Candidates.Add(World->GetOutermost()->GetName());

    for (const FString& Candidate : Candidates)
    {
        const FString Room = FFXRoomLevelDiscovery::FFXLevelNameOf(Candidate);
        if (!Room.IsEmpty()) return Room;
    }

    return FString();
}

#endif
