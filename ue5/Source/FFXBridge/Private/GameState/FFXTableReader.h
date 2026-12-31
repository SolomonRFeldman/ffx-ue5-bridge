#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXStateView.h"
#include "GameState/FFXTableRecords.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXTableReader.generated.h"

class UFFXCommand;
class UFFXGearAbility;
class UFFXItem;
class UFFXKeyItem;
class UFFXMonster;

// Bot: One of FFX's tables, with where each id is in it.
template <typename TRow, typename TRecord>
class TFFXTable
{
public:
    void Open(const TCHAR* What, const TFFXStateReceiver<TRecord>& Channel) { View.Open(What, Channel, &TFFXTable::Index); }

    const TRow* Find(int32 Id) const
    {
        const FIndexed& Table = View.Get();
        const int32* Row = Table.RowOfId.Find(Id);
        return Row ? &Table.Rows[*Row] : nullptr;
    }

    const TArray<TRow>& GetAll() const { return View.Get().Rows; }

private:
    struct FIndexed
    {
        TArray<TRow> Rows;
        TMap<int32, int32> RowOfId;
    };

    static FIndexed Index(const TRecord& Record)
    {
        FIndexed Table;
        Table.Rows = Record.Rows;
        for (int32 Row = 0; Row < Table.Rows.Num(); ++Row) Table.RowOfId.Add(Table.Rows[Row].Id, Row);
        return Table;
    }

    TFFXStateView<TRecord, FIndexed> View;
};

// Bot: The objects mods get for a table's rows. Each is made as it is first asked for and kept, so an id's is always the same one.
template <typename TObject, typename TRow, typename TRecord>
class TFFXTableObjects
{
public:
    // Bot: Kept holds the objects for as long as Keeper.
    void Open(const TCHAR* What, const TFFXStateReceiver<TRecord>& Channel, UObject& InKeeper, TArray<TObjectPtr<UObject>>& InKept)
    {
        Table.Open(What, Channel);
        Keeper = &InKeeper;
        Kept = &InKept;
    }

    // Bot: Null for an id FFX doesn't have.
    TObject* Find(int32 Id) const { return Table.Find(Id) ? Get(Id) : nullptr; }

    // Bot: For an id FFX sent. One it has no row for has its id alone.
    TObject* Get(int32 Id) const
    {
        if (TObject* const* Made = Objects.Find(Id)) return *Made;
        TRow Unknown;
        Unknown.Id = Id;
        const TRow* Row = Table.Find(Id);
        TObject* Object = TObject::Make(*Keeper, Row ? *Row : Unknown);
        Kept->Add(Object);
        return Objects.Add(Id, Object);
    }

    TArray<TObject*> Get(const TArray<int32>& Ids) const
    {
        TArray<TObject*> Found;
        for (const int32 Id : Ids) Found.Add(Get(Id));
        return Found;
    }

    TArray<TObject*> GetAll() const
    {
        TArray<TObject*> All;
        for (const TRow& Row : Table.GetAll()) All.Add(Get(Row.Id));
        return All;
    }

private:
    TFFXTable<TRow, TRecord> Table;
    UObject* Keeper = nullptr;
    TArray<TObjectPtr<UObject>>* Kept = nullptr;
    mutable TMap<int32, TObject*> Objects;
};

// Bot: Keeps FFX's tables, the channels ffx.tables.*, for UFFXTableLibrary and the game state subsystems.
UCLASS()
class UFFXTableReader : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    TFFXTableObjects<UFFXCommand, FFFXCommandRecord, FFFXCommandTable> Commands;
    TFFXTableObjects<UFFXItem, FFFXItemRecord, FFFXItemTable> Items;
    TFFXTableObjects<UFFXKeyItem, FFFXKeyItemRecord, FFFXKeyItemTable> KeyItems;
    TFFXTableObjects<UFFXGearAbility, FFFXGearAbilityRecord, FFFXGearAbilityTable> GearAbilities;
    TFFXTableObjects<UFFXMonster, FFFXMonsterRecord, FFFXMonsterTable> Monsters;
    // Bot: The names of the 18, which their party members answer with.
    TFFXTable<FFFXCharacterRecord, FFFXCharacterTable> Characters;

private:
    UPROPERTY()
    TArray<TObjectPtr<UObject>> Kept;
};
