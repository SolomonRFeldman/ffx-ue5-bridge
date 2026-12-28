#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXStateView.h"
#include "GameState/FFXTableTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXTableReader.generated.h"

USTRUCT()
struct FFFXCommandTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXCommand> Rows;
};

USTRUCT()
struct FFFXItemTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXItem> Rows;
};

USTRUCT()
struct FFFXGearAbilityTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXGearAbility> Rows;
};

USTRUCT()
struct FFFXMonsterTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXMonster> Rows;
};

// Bot: What a node of the sphere grid can be. Its command is filled in by the sphere grid's subsystem.
USTRUCT()
struct FFFXSphereNodeKindRow
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() FString Description;
    UPROPERTY() int32 Amount = 0;
    UPROPERTY() TArray<EFFXStat> Stats;
    UPROPERTY() int32 CommandId = 0;
};

USTRUCT()
struct FFFXSphereNodeKindTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXSphereNodeKindRow> Rows;
};

USTRUCT()
struct FFFXCharacterTable
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXCharacter> Rows;
};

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

    // Bot: Its details, or its id alone when FFX has none.
    TRow Describe(int32 Id) const
    {
        if (const TRow* Row = Find(Id)) return *Row;
        TRow Unknown;
        Unknown.Id = Id;
        return Unknown;
    }

    TArray<TRow> Describe(const TArray<int32>& Ids) const
    {
        TArray<TRow> Described;
        for (const int32 Id : Ids) Described.Add(Describe(Id));
        return Described;
    }

    const TArray<TRow>& GetAll() const { return View.Get().Rows; }
    uint32 GetRevision() const { return View.GetRevision(); }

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

// Bot: Keeps FFX's tables, the channels ffx.tables.*, for UFFXTableLibrary and the game state subsystems.
UCLASS()
class UFFXTableReader : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    TFFXTable<FFFXCommand, FFFXCommandTable> Commands;
    TFFXTable<FFFXItem, FFFXItemTable> Items;
    TFFXTable<FFFXGearAbility, FFFXGearAbilityTable> GearAbilities;
    TFFXTable<FFFXMonster, FFFXMonsterTable> Monsters;
    TFFXTable<FFFXCharacter, FFFXCharacterTable> Characters;
    TFFXTable<FFFXSphereNodeKindRow, FFFXSphereNodeKindTable> SphereNodeKinds;
};
