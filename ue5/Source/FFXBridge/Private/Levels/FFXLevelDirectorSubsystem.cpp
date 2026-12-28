#include "Levels/FFXLevelDirectorSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "GameState/FFXLevelSubsystem.h"
#include "GameState/FFXRoomSubsystem.h"
#include "Levels/FFXMapName.h"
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
    Player = Channels.ReceiveState<FFFXPlayerRecord>(TEXT("ffx.player"));
    FfxLevel = Collection.InitializeDependency<UFFXLevelSubsystem>();
    Room = Collection.InitializeDependency<UFFXRoomSubsystem>();
}

TStatId UFFXLevelDirectorSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXLevelDirectorSubsystem, STATGROUP_Tickables);
}

void UFFXLevelDirectorSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    const FString& Shown = FfxLevel->GetLevelName();
    TArray<FString> Names = { Shown, Room->GetLevelName(), FfxLevel->GetNextLevelName() };
    if (Names == WantedNames) return;
    WantedNames = MoveTemp(Names);

    for (FResidentLevel& Resident : Residents)
    {
        if (!WantedNames.Contains(Resident.Name)) Resident.Unload();
    }
    Residents.RemoveAll([this](const FResidentLevel& Resident) { return !WantedNames.Contains(Resident.Name); });

    for (const FString& Name : WantedNames) Stream(Name);
    for (const FResidentLevel& Resident : Residents) Resident.SetVisible(Resident.Name == Shown);
}

bool UFFXLevelDirectorSubsystem::IsScriptTakeover() const
{
    FFFXPlayerRecord Record;
    return Player.TryGet(Record) && Record.bHeldByScript;
}

TArray<FFXRoomLevelAsset> UFFXLevelDirectorSubsystem::ResolveLevels(const FString& Name)
{
    FString Area, Folder;
    if (!FFXMapName::ParseAreaAndFolder(Name, Area, Folder)) return {};

    TArray<FFXRoomLevelAsset> Levels = FFXRoomLevelDiscovery::FindBase();
    if (Levels.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [level-director] the base level %s is missing; %s streams without it"),
               FFXRoomLevelDiscovery::BaseLevelPackageName, *Name);
    }
    Levels.Append(FFXRoomLevelDiscovery::Find(TEXT("_") + Folder));
    return Levels;
}

void UFFXLevelDirectorSubsystem::Stream(const FString& Name)
{
    if (Name.IsEmpty() || Residents.ContainsByPredicate([&Name](const FResidentLevel& Resident) { return Resident.Name == Name; })) return;

    const TArray<FFXRoomLevelAsset> Levels = ResolveLevels(Name);
    TArray<FString> PackageNames;
    for (const FFXRoomLevelAsset& Level : Levels) PackageNames.Add(Level.PackageName);
    UE_LOG(LogTemp, Log, TEXT("FFXBridge: [level-director] streaming %s (%s)"),
           *Name, PackageNames.IsEmpty() ? TEXT("no UE5 level") : *FString::Join(PackageNames, TEXT(", ")));

    FResidentLevel& Resident = Residents.AddDefaulted_GetRef();
    Resident.Name = Name;
    const TArray<TSet<FName>> Leaving = FFXRoomRoles::Resolve(Levels);
    for (int32 Index = 0; Index < Levels.Num(); ++Index)
    {
        if (ULevelStreamingDynamic* Level = StreamLevel(Levels[Index].PackageName))
        {
            Level->OnLevelLoaded.AddUniqueDynamic(this, &UFFXLevelDirectorSubsystem::SettleLoadedLevels);
            Resident.Levels.Add({ Level, Levels[Index], Leaving[Index] });
        }
    }
}

void UFFXLevelDirectorSubsystem::FResidentLevel::SetVisible(bool bVisible) const
{
    for (const FStreamedLevel& Level : Levels)
    {
        if (Level.Streaming.IsValid())
            Level.Streaming->SetShouldBeVisible(bVisible);
    }
}

void UFFXLevelDirectorSubsystem::FResidentLevel::Unload()
{
    SetVisible(false);
    for (const FStreamedLevel& Level : Levels)
    {
        if (Level.Streaming.IsValid())
            Level.Streaming->SetShouldBeLoaded(false);
    }
}

// Bot: Runs as each level loads, before it joins the world, so the actors leaving it never begin play.
void UFFXLevelDirectorSubsystem::FResidentLevel::SettleLoadedLevels()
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
    for (FResidentLevel& Resident : Residents) Resident.SettleLoadedLevels();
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
