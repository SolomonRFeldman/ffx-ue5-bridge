#include "Levels/FFXLevelDirectorSubsystem.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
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
    const TCHAR* LevelsRoot = TEXT("/Game/FFX/Levels");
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

    const FString Package = ResolveLevelPackage(Key);
    if (Package.IsEmpty())
        return;

    if (ApplyKey(Key, Package))
        ActiveLevelName = Key.LevelName;
}

FString UFFXLevelDirectorSubsystem::ResolveLevelPackage(const FSceneKey& Key)
{
    const FString Existing = FindExistingLevelPackage(Key);
    if (!Existing.IsEmpty())
        return Existing;

    if (CreationFailed.Contains(Key.LevelName))
        return FString();

#if WITH_EDITOR
    const FString Created = CreateLevelFromTemplate(Key);
    if (!Created.IsEmpty())
        return Created;
#else
    UE_LOG(LogTemp, Warning,
           TEXT("FFXBridge: [level-director] no level for %s and level creation needs an editor build"),
           *Key.ToString());
#endif

    CreationFailed.Add(Key.LevelName);
    return FString();
}

bool UFFXLevelDirectorSubsystem::ApplyKey(const FSceneKey& Key, const FString& PackageName)
{
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: [level-director] scene -> %s (%s)"), *Key.ToString(), *PackageName);

    if (Key.IsBattle())
    {
        if (ResidentBattleLevel.IsValid() && ResidentBattleLevelName != Key.LevelName)
        {
            UnloadLevel(ResidentBattleLevel.Get());
            ResidentBattleLevel = nullptr;
        }
        if (!ResidentBattleLevel.IsValid())
        {
            ResidentBattleLevel = StreamLevel(PackageName);
            if (!ResidentBattleLevel.IsValid())
                return false;
            ResidentBattleLevelName = Key.LevelName;
        }
        SetLevelVisible(ResidentBattleLevel.Get(), true);
        SetLevelVisible(ResidentFieldLevel.Get(), false);
        return true;
    }

    if (ResidentFieldLevel.IsValid() && ResidentFieldLevelName != Key.LevelName)
    {
        UnloadLevel(ResidentFieldLevel.Get());
        ResidentFieldLevel = nullptr;
        if (ResidentBattleLevel.IsValid())
        {
            UnloadLevel(ResidentBattleLevel.Get());
            ResidentBattleLevel = nullptr;
        }
    }
    if (!ResidentFieldLevel.IsValid())
    {
        ResidentFieldLevel = StreamLevel(PackageName);
        if (!ResidentFieldLevel.IsValid())
            return false;
        ResidentFieldLevelName = Key.LevelName;
    }
    SetLevelVisible(ResidentFieldLevel.Get(), true);
    SetLevelVisible(ResidentBattleLevel.Get(), false);
    return true;
}

FString UFFXLevelDirectorSubsystem::FindExistingLevelPackage(const FSceneKey& Key) const
{
    const FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");

    TArray<FAssetData> Assets;
    Registry.Get().GetAssetsByPath(FName(LevelsRoot), Assets, /*bRecursive*/ true);

    const FString Suffix = LevelNameSuffix(Key);
    for (const FAssetData& Asset : Assets)
    {
        if (Asset.AssetClassPath != UWorld::StaticClass()->GetClassPathName())
            continue;
        if (Asset.AssetName.ToString().EndsWith(Suffix))
            return Asset.PackageName.ToString();
    }
    return FString();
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
        ? FString::Printf(TEXT("%s/%s/Battle"), LevelsRoot, *Area)
        : FString::Printf(TEXT("%s/%s"), LevelsRoot, *Area);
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

void UFFXLevelDirectorSubsystem::SetLevelVisible(ULevelStreamingDynamic* Level, bool bVisible)
{
    if (Level)
        Level->SetShouldBeVisible(bVisible);
}

void UFFXLevelDirectorSubsystem::UnloadLevel(ULevelStreamingDynamic* Level)
{
    if (!Level)
        return;
    Level->SetShouldBeVisible(false);
    Level->SetShouldBeLoaded(false);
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
