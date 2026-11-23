#include "Levels/FFXLevelDirectorSubsystem.h"

#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXRoomReplacementSummary.h"
#include "Levels/FFXRoomRoles.h"
#include "Mods/FFXModLoadOrder.h"
#include "Modules/ModuleManager.h"

#if WITH_EDITOR
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    const FString LevelsRoot = FFXRoomLevelDiscovery::LevelsFolderOf(FFXModLoadOrder::ProjectRoot);
    const TCHAR* TemplateObjectPath = TEXT("/Game/FFX/Levels/SceneTemplate.SceneTemplate");
}

bool UFFXLevelDirectorSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    if (!Super::ShouldCreateSubsystem(Outer))
        return false;

    const UWorld* World = Cast<UWorld>(Outer);
    return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

TStatId UFFXLevelDirectorSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXLevelDirectorSubsystem, STATGROUP_Tickables);
}

void UFFXLevelDirectorSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    FFXSceneIdentity Identity;
    if (!IdentityReader.Poll(Identity) || Identity.LevelName.IsEmpty())
        return;

    if (Identity.LevelName == ActiveLevelName)
        return;

    FSceneKey Key;
    Key.LevelName = Identity.LevelName;
    Key.DisplayName = Identity.DisplayName;
    if (!FFXSceneIdentityReader::ParseAreaAndFolder(Key.LevelName, Key.AreaCode, Key.Folder))
        return;

    const TArray<FFXRoomLevelAsset> Levels = ResolveLevels(Key);
    if (Levels.IsEmpty())
        return;

    if (ApplyKey(Key, Levels))
        ActiveLevelName = Key.LevelName;
}

TArray<FFXRoomLevelAsset> UFFXLevelDirectorSubsystem::ResolveLevels(const FSceneKey& Key)
{
    const TArray<FFXRoomLevelAsset> Existing = FFXRoomLevelDiscovery::Find(LevelNameSuffix(Key));
    if (!Existing.IsEmpty())
        return Existing;

    if (CreationFailed.Contains(Key.LevelName))
        return {};

#if WITH_EDITOR
    const FString Created = CreateLevelFromTemplate(Key);
    if (!Created.IsEmpty())
        return { { Created, FFXModLoadOrder::ProjectPriority, TArray<FFXRoomActorClaims>() } };
#else
    UE_LOG(LogTemp, Warning,
           TEXT("FFXBridge: [level-director] no level for %s and level creation needs an editor build"),
           *Key.ToString());
#endif

    CreationFailed.Add(Key.LevelName);
    return {};
}

bool UFFXLevelDirectorSubsystem::ApplyKey(const FSceneKey& Key, const TArray<FFXRoomLevelAsset>& Levels)
{
    TArray<FString> PackageNames;
    for (const FFXRoomLevelAsset& Level : Levels) PackageNames.Add(Level.PackageName);
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: [level-director] scene -> %s (%s)"),
           *Key.ToString(), *FString::Join(PackageNames, TEXT(", ")));

    if (Key.IsBattle())
    {
        if (!StreamRoom(ResidentBattle, Key, Levels))
            return false;
        ResidentBattle.SetVisible(true);
        ResidentField.SetVisible(false);
        return true;
    }

    if (!ResidentField.IsEmpty() && ResidentField.LevelName != Key.LevelName)
        ResidentBattle.Unload();
    if (!StreamRoom(ResidentField, Key, Levels))
        return false;
    ResidentField.SetVisible(true);
    ResidentBattle.SetVisible(false);
    return true;
}

bool UFFXLevelDirectorSubsystem::StreamRoom(FResidentRoom& Room, const FSceneKey& Key, const TArray<FFXRoomLevelAsset>& Levels)
{
    if (!Room.IsEmpty() && Room.LevelName == Key.LevelName)
        return true;

    Room.Unload();
    const TArray<TSet<FName>> Leaving = FFXRoomRoles::Resolve(Levels);
    for (int32 Index = 0; Index < Levels.Num(); ++Index)
    {
        if (ULevelStreamingDynamic* Level = StreamLevel(Levels[Index].PackageName))
        {
            Level->OnLevelLoaded.AddUniqueDynamic(this, &UFFXLevelDirectorSubsystem::SettleLoadedLevels);
            Room.Levels.Add({ Level, Levels[Index], Leaving[Index] });
        }
    }
    if (Room.IsEmpty())
        return false;

    Room.LevelName = Key.LevelName;
    return true;
}

void UFFXLevelDirectorSubsystem::FResidentRoom::SetVisible(bool bVisible) const
{
    for (const FStreamedLevel& Level : Levels)
    {
        if (Level.Streaming.IsValid())
            Level.Streaming->SetShouldBeVisible(bVisible);
    }
}

void UFFXLevelDirectorSubsystem::FResidentRoom::Unload()
{
    for (const FStreamedLevel& Level : Levels)
    {
        if (!Level.Streaming.IsValid())
            continue;
        Level.Streaming->SetShouldBeVisible(false);
        Level.Streaming->SetShouldBeLoaded(false);
    }
    Levels.Reset();
    LevelName.Reset();
}

// Bot: Runs as each level loads, before it joins the world, so the actors leaving it never begin play.
void UFFXLevelDirectorSubsystem::FResidentRoom::SettleLoadedLevels()
{
    for (FStreamedLevel& Level : Levels)
    {
        ULevel* Loaded = Level.Streaming.IsValid() ? Level.Streaming->GetLoadedLevel() : nullptr;
        if (!Loaded || Level.bSettled)
            continue;
        Level.bSettled = true;

        if (Level.Asset.Claims.Get(TArray<FFXRoomActorClaims>()) != FFXRoomReplacementSummary::Of(*Loaded))
        {
            UE_LOG(LogTemp, Error,
                   TEXT("FFXBridge: [room-roles] %s's replacements differ from those it was saved with; save the level"),
                   *Level.Asset.PackageName);
        }
        FFXRoomRoles::RemoveLeaving(*Loaded, Level.Leaving);
    }
}

void UFFXLevelDirectorSubsystem::SettleLoadedLevels()
{
    ResidentField.SettleLoadedLevels();
    ResidentBattle.SettleLoadedLevels();
}

#if WITH_EDITOR
FString UFFXLevelDirectorSubsystem::CreateLevelFromTemplate(const FSceneKey& Key)
{
    UWorld* TemplateWorld = LoadObject<UWorld>(nullptr, TemplateObjectPath);
    if (!TemplateWorld)
    {
        UE_LOG(LogTemp, Error,
               TEXT("FFXBridge: [level-director] template level %s is missing - no scene level for %s"),
               TemplateObjectPath, *Key.ToString());
        return FString();
    }

    const FString Area = AreaDisplayName(Key.AreaCode);
    const FString Directory = Key.IsBattle()
        ? FString::Printf(TEXT("%s/%s/Battle"), *LevelsRoot, *Area)
        : FString::Printf(TEXT("%s/%s"), *LevelsRoot, *Area);
    const FString Name = LevelAssetName(Key);

    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
    UObject* Duplicated = AssetTools.DuplicateAsset(Name, Directory, TemplateWorld);
    if (!Duplicated)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [level-director] duplicating template to %s/%s failed"),
               *Directory, *Name);
        return FString();
    }

    UPackage* Package = Duplicated->GetOutermost();
    const FString FileName =
        FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetMapPackageExtension());

    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
    if (UPackage::SavePackage(Package, Duplicated, *FileName, SaveArgs))
    {
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: [level-director] created %s"), *Package->GetName());
    }
    else
    {
        UE_LOG(LogTemp, Warning,
               TEXT("FFXBridge: [level-director] save failed for %s (level still usable this session)"),
               *Package->GetName());
    }

    return Package->GetName();
}
#endif

ULevelStreamingDynamic* UFFXLevelDirectorSubsystem::StreamLevel(const FString& PackageName)
{
    bool bSuccess = false;
    ULevelStreamingDynamic* Level = ULevelStreamingDynamic::LoadLevelInstance(
        GetWorld(), PackageName, FVector::ZeroVector, FRotator::ZeroRotator, bSuccess);

    if (!bSuccess || !Level)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [level-director] failed to stream %s"), *PackageName);
        return nullptr;
    }
    return Level;
}

FString UFFXLevelDirectorSubsystem::AreaDisplayName(const FString& AreaCode)
{
    static const TMap<FString, FString> Names = {
        { TEXT("titl"), TEXT("Title") },
        { TEXT("znkd"), TEXT("Zanarkand") },
        { TEXT("dome"), TEXT("ZanarkandDome") },
        { TEXT("bsil"), TEXT("Besaid") },
        { TEXT("bsyt"), TEXT("Besaid") },
        { TEXT("bsmm"), TEXT("Besaid") },
        { TEXT("bsvr"), TEXT("Besaid") },
        { TEXT("klyt"), TEXT("Kilika") },
        { TEXT("klmm"), TEXT("Kilika") },
        { TEXT("luca"), TEXT("Luca") },
        { TEXT("bltz"), TEXT("Blitzball") },
        { TEXT("mihn"), TEXT("MiihenHighroad") },
        { TEXT("guad"), TEXT("Guadosalam") },
        { TEXT("kami"), TEXT("ThunderPlains") },
        { TEXT("maca"), TEXT("Macalania") },
        { TEXT("mcfr"), TEXT("Macalania") },
        { TEXT("mcyt"), TEXT("Macalania") },
        { TEXT("bika"), TEXT("Bikanel") },
        { TEXT("nagi"), TEXT("CalmLands") },
        { TEXT("hiku"), TEXT("Airship") },
        { TEXT("omeg"), TEXT("OmegaRuins") },
        { TEXT("sins"), TEXT("Sin") },
    };
    const FString* Found = Names.Find(AreaCode);
    return Found ? *Found : AreaCode;
}

// Gets the display name for a level, otherwise falls back to area name.
// However the only key that matters for level matching is the suffix.
FString UFFXLevelDirectorSubsystem::LevelAssetName(const FSceneKey& Key)
{
    const FString Prefix = Key.DisplayName.IsEmpty()
        ? AreaDisplayName(Key.AreaCode)
        : SanitiseForAssetName(Key.DisplayName);

    return FString::Printf(TEXT("%s%s"), *Prefix, *LevelNameSuffix(Key));
}

FString UFFXLevelDirectorSubsystem::LevelNameSuffix(const FSceneKey& Key)
{
    return FString::Printf(TEXT("_%s"), *Key.Folder);
}

// Pascal cases level names: "Besaid Village" -> "BesaidVillage"
FString UFFXLevelDirectorSubsystem::SanitiseForAssetName(const FString& Text)
{
    FString Result;
    Result.Reserve(Text.Len());

    bool bStartOfWord = true;
    for (const TCHAR Character : Text)
    {
        if (!FChar::IsAlnum(Character))
        {
            bStartOfWord = true;
            continue;
        }
        Result.AppendChar(bStartOfWord ? FChar::ToUpper(Character) : Character);
        bStartOfWord = false;
    }

    return Result;
}

FString UFFXLevelDirectorSubsystem::FSceneKey::ToString() const
{
    return DisplayName.IsEmpty()
        ? LevelName
        : FString::Printf(TEXT("%s (%s)"), *LevelName, *DisplayName);
}
