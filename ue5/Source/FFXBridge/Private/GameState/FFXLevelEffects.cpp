#include "GameState/FFXLevelEffects.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXLevelEffect.h"
#include "GameState/FFXLevelSubsystem.h"
#include "UObject/GCObject.h"

FFFXLevelEffects::FFFXLevelEffects(UFFXChannelSubsystem& Channels, UFFXLevelSubsystem& InOwner)
    : Owner(InOwner)
    , Channel(Channels.ReceiveState<FFFXLevelEffectsRecord>(TEXT("ffx.level.effects")))
{
    Channel.Changed(&Owner, [this] { Follow(); });
}

void FFFXLevelEffects::Follow()
{
    FFFXLevelEffectsRecord Record; // Bot: stays empty once FFX stops
    Channel.TryGet(Record);
    if (Record.LevelName != LevelName) SetCount(0);
    LevelName = Record.LevelName;
    SetCount(Record.Entries.Num());
    for (int32 Entry = 0; Entry < Effects.Num(); ++Entry) *Effects[Entry]->Record = MoveTemp(Record.Entries[Entry]);
}

void FFFXLevelEffects::SetCount(int32 Count)
{
    while (Effects.Num() > Count) Effects.Pop()->bPresent = false;
    while (Effects.Num() < Count)
    {
        UFFXLevelEffect* Effect = NewObject<UFFXLevelEffect>(&Owner);
        Effect->LevelName = LevelName;
        Effect->Entry = Effects.Num();
        Effect->bPresent = true;
        Effect->Record = MakePimpl<FFFXLevelEffectRecord>();
        Effects.Add(Effect);
    }
}

TArray<UFFXLevelEffect*> FFFXLevelEffects::Get() const
{
    return ObjectPtrDecay(Effects);
}

void FFFXLevelEffects::AddReferencedObjects(FReferenceCollector& Collector)
{
    Collector.AddReferencedObjects(Effects);
}
