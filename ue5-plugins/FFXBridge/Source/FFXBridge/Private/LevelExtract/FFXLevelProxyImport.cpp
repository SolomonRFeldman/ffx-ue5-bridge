#include "LevelExtract/FFXLevelProxyImport.h"

#if WITH_EDITOR

#include "FFXEditorNotify.h"
#include "LevelExtract/FFXLevelExtractClient.h"
#include "LevelExtract/FFXLevelPayload.h"
#include "LevelExtract/FFXLevelProxyImporter.h"

#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Internationalization/Regex.h"
#include "Misc/PackageName.h"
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
        Candidates.Add(FPackageName::GetShortName(Current->GetOutermost()->GetName()));
    }
    Candidates.Add(FPackageName::GetShortName(World->GetOutermost()->GetName()));

    // Bot: Folders are <area(4)><nn> with an optional battle-arena suffix: bsil05, bsil05_a.
    const FRegexPattern FolderPattern(TEXT("_([a-z]{4}[0-9]{2}(?:_[a-z0-9]+)?)$"));

    for (const FString& Candidate : Candidates)
    {
        FRegexMatcher Matcher(FolderPattern, Candidate.ToLower());
        if (!Matcher.FindNext()) continue;

        const FString FolderName = Matcher.GetCaptureGroup(1);
        const TCHAR* Kind = FolderName.Contains(TEXT("_")) ? TEXT("btlmap") : TEXT("map");
        return FString::Printf(TEXT("%s/%s/%s"), Kind, *FolderName.Left(4), *FolderName);
    }

    return FString();
}

#endif
