#include "GameState/FFXStorySubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXSaveVariables.h"
#include "GameState/FFXSessionSubsystem.h"
#include "GameState/FFXStateView.h"
#include "GameState/FFXStoryRecords.h"
#include "GameState/FFXTableReader.h"
#include "GameState/FFXVariableListeners.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXStorySubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXStoryTypes)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXStoryRecords)

class FFFXStoryViews
{
public:
    explicit FFFXStoryViews(UFFXChannelSubsystem& Channels)
    {
        Story.Open(TEXT("story"), Channels.ReceiveState<FFFXStoryRecord>(TEXT("ffx.story")), [](const FFFXStoryRecord& Sent) { return Sent; });
        Save.Open(TEXT("save"), Channels.ReceiveState<FFFXSaveRecord>(TEXT("ffx.story.save")), [](const FFFXSaveRecord& Sent) { return Sent.Bytes; });
    }

    TFFXStateView<FFFXStoryRecord, FFFXStoryRecord> Story;
    TFFXStateView<FFFXSaveRecord, TArray<uint8>> Save;
};

namespace
{
    constexpr int32 PrimerCount = 26;

    // Bot: FFX's ids for monsters, as FFFXMonster has them, start here.
    constexpr int32 FirstMonsterId = 0x1000;

    template <typename TBit>
    bool HasBit(uint32 Field, TBit Bit)
    {
        return (Field >> static_cast<uint32>(Bit) & 1u) != 0;
    }

    // Bot: The entry of an id FFX keeps one for; any other id is an error.
    template <typename T>
    T EntryOf(const TArray<T>& Entries, int32 Index, const TCHAR* What, int32 Id)
    {
        return ensureMsgf(Entries.IsValidIndex(Index), TEXT("FFXBridge: FFX keeps no %s for id %d."), What, Id) ? Entries[Index] : T();
    }

    template <typename TEnum>
    FString NamesOf(uint32 Field)
    {
        const UEnum& Enum = *StaticEnum<TEnum>();
        TArray<FString> Names;
        for (int32 Bit = 0; Bit < Enum.NumEnums() - 1; ++Bit)
        {
            if (HasBit(Field, Bit)) Names.Add(Enum.GetNameStringByIndex(Bit));
        }
        return FString::Join(Names, TEXT(", "));
    }
}

void UFFXStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    Tables = Collection.InitializeDependency<UFFXTableReader>();
    Views = MakePimpl<FFFXStoryViews>(*Collection.InitializeDependency<UFFXChannelSubsystem>());
    Listeners = MakePimpl<FFFXVariableListeners>();
}

void UFFXStorySubsystem::Deinitialize()
{
    Listeners.Reset();
    Super::Deinitialize();
}

int32 UFFXStorySubsystem::GetProgress() const { return Views->Story.Get().Progress; }
bool UFFXStorySubsystem::HasJechtSphere(EFFXJechtSphere Sphere) const { return HasBit(Views->Story.Get().JechtSpheres, Sphere); }
bool UFFXStorySubsystem::HasOptionalAeon(EFFXOptionalAeon Aeon) const { return HasBit(Views->Story.Get().OptionalAeons, Aeon); }
bool UFFXStorySubsystem::IsAirshipPlaceUnlocked(EFFXAirshipPlace Place) const { return HasBit(Views->Story.Get().AirshipPlaces, Place); }
int32 UFFXStorySubsystem::GetVariable(int32 Offset, EFFXVariableType Type) const { return FFXSaveVariables::Read(Views->Save.Get(), Offset, Type); }
float UFFXStorySubsystem::GetFloatVariable(int32 Offset) const { return FFXSaveVariables::ReadFloat(Views->Save.Get(), Offset); }

bool UFFXStorySubsystem::HasPrimer(int32 Volume) const
{
    const bool bIsVolume = Volume >= 1 && Volume <= PrimerCount;
    return ensureMsgf(bIsVolume, TEXT("FFXBridge: there is no Al Bhed primer %d."), Volume) && HasBit(Views->Story.Get().Primers, Volume - 1);
}

EFFXCelestialWeapon UFFXStorySubsystem::GetCelestialWeapon(int32 CharacterId) const
{
    return EntryOf(Views->Story.Get().CelestialWeapons, CharacterId, TEXT("celestial weapon"), CharacterId);
}

int32 UFFXStorySubsystem::GetAffection(int32 CharacterId) const
{
    return EntryOf(Views->Story.Get().Affection, CharacterId, TEXT("affection"), CharacterId);
}

int32 UFFXStorySubsystem::GetCaptureCount(int32 MonsterId) const
{
    return EntryOf(Views->Story.Get().Captures, MonsterId - FirstMonsterId, TEXT("captures"), MonsterId);
}

TArray<FFFXCapture> UFFXStorySubsystem::GetCaptures() const
{
    TArray<FFFXCapture> Caught;
    for (const FFFXMonster& Monster : Tables->Monsters.GetAll())
    {
        if (const int32 Count = GetCaptureCount(Monster.Id)) Caught.Add({ Monster, Count });
    }
    return Caught;
}

FDelegateHandle UFFXStorySubsystem::OnVariableChanged(int32 Offset, EFFXVariableType Type, const UObject* Owner, TFunction<void(int32 Value, int32 PreviousValue)> Handler)
{
    return Listeners->Add(Views->Save.Get(), Offset, Type, Owner, MoveTemp(Handler));
}

void UFFXStorySubsystem::StopListening(FDelegateHandle Listener)
{
    if (Listeners) Listeners->Remove(Listener);
}

void UFFXStorySubsystem::RaiseEvents()
{
    const bool bTell = IsSameGame();
    const int32 Before = ToldProgress;
    ToldProgress = GetProgress();
    if (bTell && ToldProgress != Before) OnProgressed.Broadcast(ToldProgress, Before);
    if (!Listeners->IsEmpty()) Listeners->Follow(Views->Save.Get(), bTell);
}

bool UFFXStorySubsystem::IsSameGame()
{
    const uint32 Before = ToldGamesStarted;
    ToldGamesStarted = Session->GetGamesStarted();
    return ToldGamesStarted == Before && !Session->IsGameStarting() && Session->IsInPlay();
}

FString UFFXStorySubsystem::Describe() const
{
    const FFFXStoryRecord& Now = Views->Story.Get();

    TArray<FString> Primers;
    for (int32 Volume = 1; Volume <= PrimerCount; ++Volume)
    {
        if (HasPrimer(Volume)) Primers.Add(FString::FromInt(Volume));
    }

    TArray<FString> Lines = {
        FString::Printf(TEXT("progress %d"), Now.Progress),
        TEXT("primers ") + FString::Join(Primers, TEXT(", ")),
        TEXT("jecht spheres ") + NamesOf<EFFXJechtSphere>(Now.JechtSpheres),
        TEXT("optional aeons ") + NamesOf<EFFXOptionalAeon>(Now.OptionalAeons),
        TEXT("airship places ") + NamesOf<EFFXAirshipPlace>(Now.AirshipPlaces),
        TEXT("celestial weapons ") + FString::JoinBy(Now.CelestialWeapons, TEXT(", "), [](EFFXCelestialWeapon Weapon) { return UEnum::GetValueAsString(Weapon); }),
        TEXT("affection ") + FString::JoinBy(Now.Affection, TEXT(", "), [](int32 Fondness) { return FString::FromInt(Fondness); }),
    };
    for (const FFFXCapture& Capture : GetCaptures()) Lines.Add(FString::Printf(TEXT("caught %s x%d"), *Capture.Monster.Name, Capture.Count));
    return FString::Join(Lines, TEXT("\n"));
}
