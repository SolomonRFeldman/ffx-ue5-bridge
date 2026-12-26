#include "Levels/FFXLevelDirectorSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXRoomReplacementSummary.h"
#include "Levels/FFXRoomRoles.h"

bool UFFXLevelDirectorSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    if (!Super::ShouldCreateSubsystem(Outer))
        return false;

    const UWorld* World = Cast<UWorld>(Outer);
    return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

void UFFXLevelDirectorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Scene = Channels.ReceiveState<FFFXSceneIdentity>(TEXT("ffx.scene"));
}

TStatId UFFXLevelDirectorSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXLevelDirectorSubsystem, STATGROUP_Tickables);
}

void UFFXLevelDirectorSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    FFFXSceneIdentity Identity;
    const bool bHasScene = Scene.TryGet(Identity) && !Identity.LevelName.IsEmpty();
    bScriptTakeover = bHasScene && Identity.bScriptTakeover;
    if (!bHasScene)
        return;

    if (Identity.LevelName == ActiveLevelName)
        return;

    FSceneKey Key;
    Key.LevelName = Identity.LevelName;
    Key.DisplayName = Identity.DisplayName;
    FString AreaCode;
    if (!FFFXSceneIdentity::ParseAreaAndFolder(Key.LevelName, AreaCode, Key.Folder))
        return;

    if (ApplyKey(Key, ResolveLevels(Key)))
        ActiveLevelName = Key.LevelName;
}

FString UFFXLevelDirectorSubsystem::GetRoomName() const
{
    FFFXSceneIdentity Identity;
    return Scene.TryGet(Identity) ? Identity.LevelName : FString();
}

TArray<FFXRoomLevelAsset> UFFXLevelDirectorSubsystem::ResolveLevels(const FSceneKey& Key)
{
    TArray<FFXRoomLevelAsset> Levels = FFXRoomLevelDiscovery::FindBase();
    if (Levels.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [level-director] the base level %s is missing; %s streams without it"),
               FFXRoomLevelDiscovery::BaseLevelPackageName, *Key.ToString());
    }
    Levels.Append(FFXRoomLevelDiscovery::Find(TEXT("_") + Key.Folder));
    return Levels;
}

bool UFFXLevelDirectorSubsystem::ApplyKey(const FSceneKey& Key, const TArray<FFXRoomLevelAsset>& Levels)
{
    TArray<FString> PackageNames;
    for (const FFXRoomLevelAsset& Level : Levels) PackageNames.Add(Level.PackageName);
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: [level-director] scene -> %s (%s)"),
           *Key.ToString(), PackageNames.IsEmpty() ? TEXT("no UE5 level") : *FString::Join(PackageNames, TEXT(", ")));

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
    if (Levels.IsEmpty())
        return true;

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
    SetVisible(false);
    for (const FStreamedLevel& Level : Levels)
    {
        if (Level.Streaming.IsValid())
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

FString UFFXLevelDirectorSubsystem::FSceneKey::ToString() const
{
    return DisplayName.IsEmpty()
        ? LevelName
        : FString::Printf(TEXT("%s (%s)"), *LevelName, *DisplayName);
}
