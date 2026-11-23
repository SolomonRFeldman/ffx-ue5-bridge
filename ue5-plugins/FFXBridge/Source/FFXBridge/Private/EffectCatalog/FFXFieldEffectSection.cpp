#include "EffectCatalog/FFXFieldEffectSection.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXModelLabel.h"
#include "Engine/Engine.h"
#include "LevelExtract/FFXFieldEffectProxyTags.h"
#include "Replacement/FFXFieldEffectDefinition.h"
#include "Replacement/FFXReplacementMap.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Replacement/FFXRuleEdits.h"

namespace
{
    constexpr int32 SharedReach = 5;
    constexpr int32 RoomsInTooltip = 12;

    const FString SharedGroup  = FString::Printf(TEXT("In %d or more rooms"), SharedReach);
    const FString RoomsGroup   = TEXT("Rooms");
    const FString BattleGroup  = TEXT("Battle maps");
    const FString UnlistedGroup = TEXT("Rules no row shows");

    UFFXReplacementSubsystem& FieldEffectSectionReplacements() { return *GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>(); }

    FString EntryCount(int32 Count) { return FString::Printf(TEXT("%d %s"), Count, Count == 1 ? TEXT("entry") : TEXT("entries")); }

    // Bot: A field effect row's entries: in every room for a shared row, in its room for a room row. A stand-in ticked
    // adds them to the definition's rule spawning it; Hide only moves them into one rule that only hides; removing takes
    // them out of every rule.
    class FFieldEffectStandIn : public TFFXKeyedStandInTarget<FFFXFieldEffectEntry>
    {
    public:
        FFieldEffectStandIn(uint64 InDefinition, TArray<FFFXFieldEffectEntry> InEntries, FString InName)
            : TFFXKeyedStandInTarget(MoveTemp(InEntries), TEXT("entry"), TEXT("entries")), Definition(InDefinition), Name(MoveTemp(InName)) {}

        virtual void SetStandIn(const TSoftClassPtr<AActor>& ReplacedBy, bool bSpawns) override
        {
            FieldEffectSectionReplacements().EditMap([&](UFFXReplacementMap& Map)
            {
                return bSpawns ? FFXFieldEffectRuleEdits::AddStandIn(Map, Definition, Keys, Name, ReplacedBy)
                               : FFXFieldEffectRuleEdits::RemoveStandIn(Map, Definition, Keys, Name, ReplacedBy);
            });
        }

        virtual void HideOnly() override
        {
            FieldEffectSectionReplacements().EditMap([this](UFFXReplacementMap& Map) { return FFXFieldEffectRuleEdits::HideOnly(Map, Definition, Keys, Name); });
        }

        virtual void Remove() override
        {
            FieldEffectSectionReplacements().EditMap([this](UFFXReplacementMap& Map) { return FFXFieldEffectRuleEdits::Remove(Map, Keys); });
        }

    protected:
        virtual const TFFXEffectRules<FFFXFieldEffectEntry>& Rules() const override { return FieldEffectSectionReplacements().GetFieldEffectRules(); }

    private:
        uint64 Definition;
        FString Name;
    };

    // Bot: The name of the rule listing the most of Entries, its first at each entry counting, empty when none does.
    FString RuleNameOf(const TArray<FFFXFieldEffectEntry>& Entries, const TFFXEffectRules<FFFXFieldEffectEntry>& Rules)
    {
        TMap<const FFFXEffectRule*, int32> Held;
        for (const FFFXFieldEffectEntry& Entry : Entries)
        {
            const TConstArrayView<FFFXEffectRule> AtEntry = Rules.At(Entry);
            if (!AtEntry.IsEmpty()) ++Held.FindOrAdd(&AtEntry[0]);
        }
        const FFFXEffectRule* Most = nullptr;
        int32 MostHeld = 0;
        for (const TPair<const FFFXEffectRule*, int32>& Rule : Held)
        {
            if (Rule.Value > MostHeld)
            {
                Most = Rule.Key;
                MostHeld = Rule.Value;
            }
        }
        return Most ? Most->Name : FString();
    }

    // Bot: Where a level's rows sit: "map/bsil/bsil05" is Rooms > bsil > bsil05, "btlmap/bsil/bsil05_a" Battle maps > bsil > bsil05_a.
    struct FLevelPlace
    {
        FString Group;
        FString Area;
        FString Room;
    };

    FLevelPlace PlaceOf(const FString& Level)
    {
        TArray<FString> Parts;
        Level.ParseIntoArray(Parts, TEXT("/"));
        return { Parts[0] == TEXT("btlmap") ? BattleGroup : RoomsGroup, Parts.Num() == 3 ? Parts[1] : Level, Parts.Last() };
    }

    // Bot: A room's row of a definition: "Rooms/bsil/bsil05/<definition>", as Build lays it out.
    FString RoomRowId(const FString& Level, const FString& DefinitionText)
    {
        const FLevelPlace Place = PlaceOf(Level);
        return FString::Join(TArray<FString>{ Place.Group, Place.Area, Place.Room, DefinitionText }, TEXT("/"));
    }

    FFFXEffectItemPtr MakeRow(const FString& ParentId, const FString& Label, const FString& Detail)
    {
        FFFXEffectItemPtr Row = MakeShared<FFFXEffectItem>();
        Row->Id = ParentId + TEXT("/") + Label;
        Row->Label = Label;
        Row->Detail = Detail;
        return Row;
    }

    FString RoomList(const TArray<FString>& Levels)
    {
        TArray<FString> Shown(Levels.GetData(), FMath::Min(Levels.Num(), RoomsInTooltip));
        FString List = FString::Join(Shown, TEXT("\n"));
        if (Levels.Num() > RoomsInTooltip) List += FString::Printf(TEXT("\nand %d more"), Levels.Num() - RoomsInTooltip);
        return List;
    }

    // Bot: The model a definition's row is named by: one its entries in this room are attached to, else the one most
    // levels attach it to. Empty when no event script attaches it.
    FString ModelOf(const FFFXCatalogFieldEffect& Effect, const FFFXCatalogFieldLevel* Level, const TArray<int32>& Entries)
    {
        if (Level != nullptr)
        {
            for (const int32 Entry : Entries)
            {
                if (!Level->EntryModels[Entry].IsEmpty()) return Level->EntryModels[Entry][0];
            }
        }
        return Effect.Models.IsEmpty() ? FString() : Effect.Models[0].Key;
    }

    FString AttachedTo(const FFFXCatalogFieldEffect& Effect)
    {
        TArray<FString> Lines;
        for (const TPair<FString, int32>& Model : Effect.Models)
        {
            Lines.Add(FString::Printf(TEXT("attached to %s in %d of %d rooms"), *Model.Key, Model.Value, Effect.Levels.Num()));
        }
        return FString::Join(Lines, TEXT("\n"));
    }

    // Bot: A definition's row; Entries are its fp entry indices in Level, the room the row is under; Level is null for
    // the definition's shared row. RowEntries are the (room, entry) pairs the row sets.
    FFFXEffectItemPtr MakeFieldEffectItem(const FString& ParentId, const FFFXCatalogFieldEffect& Effect, const FString& RuleName,
                                          const FFFXCatalogFieldLevel* Level, const TArray<int32>& Entries, TArray<FFFXFieldEffectEntry> RowEntries)
    {
        const FString DefinitionText = FFXFieldEffectDefinition::ToText(Effect.Definition);
        const int32 Reach = Effect.Levels.Num();

        TArray<FString> Parts;
        if (!Entries.IsEmpty())
        {
            TArray<FString> Indices;
            for (const int32 Entry : Entries) Indices.Add(FString::FromInt(Entry));
            Parts.Add(FString::Printf(TEXT("%s %s"), Entries.Num() == 1 ? TEXT("entry") : TEXT("entries"), *FString::Join(Indices, TEXT(", "))));
        }
        Parts.Add(DefinitionText);
        Parts.Add(Reach == 1 ? FString(TEXT("only here")) : FString::Printf(TEXT("in %d rooms"), Reach));

        const FString Model = ModelOf(Effect, Level, Entries);
        const FString Named = Model.IsEmpty() ? Effect.Kind : FString::Printf(TEXT("%s · %s"), *FFXModelLabel::Of(Model), *Effect.Kind);

        FFFXEffectItemPtr Row = MakeRow(ParentId, DefinitionText, FString::Join(Parts, TEXT(" · ")));
        Row->Label = RuleName.IsEmpty() ? Named : FString::Printf(TEXT("%s (%s)"), *RuleName, *Effect.Kind);
        Row->Tooltip = Effect.Models.IsEmpty()
            ? FString::Printf(TEXT("%s\n%s"), *Row->Detail, *RoomList(Effect.Levels))
            : FString::Printf(TEXT("%s\n%s\n%s"), *Row->Detail, *AttachedTo(Effect), *RoomList(Effect.Levels));
        const FString StandInName = Level ? FString::Printf(TEXT("%s (%s)"), *Named, *PlaceOf(Level->Level).Room) : Named;
        Row->StandIn = MakeShared<FFieldEffectStandIn>(Effect.Definition, MoveTemp(RowEntries), StandInName);
        return Row;
    }

    // Bot: Why the tree can't be built from the catalog: a level that isn't a path, or an entry whose definition it doesn't list.
    FString Inconsistency(const FFFXFieldEffectCatalog& Catalog)
    {
        for (const FFFXCatalogFieldLevel& Level : Catalog.Levels)
        {
            if (Level.Level.IsEmpty()) return TEXT("The field effect catalog has a level with no name; run Dump FFX again.");
            for (const uint64 Definition : Level.Entries)
            {
                if (!Catalog.Definitions.Contains(Definition))
                    return FString::Printf(TEXT("The field effect catalog lists %s in %s but not among its definitions; run Dump FFX again."),
                                           *FFXFieldEffectDefinition::ToText(Definition), *Level.Level);
            }
        }
        return FString();
    }
}

FText FFFXFieldEffectSection::SearchHint() const
{
    return INVTEXT("Search rooms, models, kinds or definitions, e.g. bsil05, save sphere, lens flare, 1b6a630d696d1193");
}

FText FFFXFieldEffectSection::DetailHeader() const
{
    return INVTEXT("Entries · definition · reach");
}

TArray<FString> FFFXFieldEffectSection::ExpandedAtStart() const
{
    return { SharedGroup };
}

FString FFFXFieldEffectSection::RowIdOf(const AActor& Actor) const
{
    FFXFieldEffectProxyTags::FIdentity Marker;
    if (!FFXFieldEffectProxyTags::TryRead(Actor, Marker)) return FString();
    return RoomRowId(Marker.LevelName, Marker.Definition);
}

TArray<FFFXFieldEffectEntry> FFFXFieldEffectSection::EntriesNoRowShows(const FFFXFieldEffectReplacement& Rule) const
{
    return Rule.Entries.FilterByPredicate([this](const FFFXFieldEffectEntry& Entry)
    {
        const int32* LevelIndex = LevelIndexByName.Find(Entry.LevelName);
        return !LevelIndex || !Catalog.Levels[*LevelIndex].Entries.IsValidIndex(Entry.Entry);
    });
}

TArray<FString> FFFXFieldEffectSection::RowIdsOf(const FString& Level, uint64 Definition) const
{
    const FString DefinitionText = FFXFieldEffectDefinition::ToText(Definition);
    TArray<FString> Ids = { RoomRowId(Level, DefinitionText) };
    const FFFXCatalogFieldEffect* Effect = Catalog.Definitions.Find(Definition);
    if (Effect && Effect->Levels.Num() >= SharedReach) Ids.Add(SharedGroup + TEXT("/") + DefinitionText);
    return Ids;
}

FFFXEffectLiveChange FFFXFieldEffectSection::ReadLive()
{
    PlayingById.Reset();

    FFFXEffectLiveChange Change;
    const UFFXFieldEffectHub* Hub = FindPlaySubsystem<UFFXFieldEffectHub>();
    if (!Hub) return Change;
    const FFFXFieldEffectSnapshot& Live = Hub->GetSnapshot();

    const int32* LevelIndex = LevelIndexByName.Find(Live.LevelName);
    if (!LevelIndex) return Change;

    const TArray<uint64>& DefinitionByEntry = Catalog.Levels[*LevelIndex].Entries;
    for (const FFFXFieldEffectInstance& Instance : Live.Instances)
    {
        if (Instance.RunState != EFFXFieldEffectRunState::Running || !DefinitionByEntry.IsValidIndex(Instance.Entry)) continue;
        for (const FString& Id : RowIdsOf(Live.LevelName, DefinitionByEntry[Instance.Entry]))
        {
            ++PlayingById.FindOrAdd(Id);
            bool bAlreadyPlayed = false;
            PlayedIds.Add(Id, &bAlreadyPlayed);
            Change.bNewlyPlayed |= !bAlreadyPlayed;
        }
    }
    return Change;
}

void FFFXFieldEffectSection::Reload()
{
    CatalogProblem.Reset();
    LevelIndexByName.Reset();
    EntriesByDefinition.Reset();
    if (FFFXFieldEffectCatalog::Load(Catalog, CatalogProblem))
    {
        CatalogProblem = Inconsistency(Catalog);
        if (CatalogProblem.IsEmpty())
        {
            for (int32 LevelIndex = 0; LevelIndex < Catalog.Levels.Num(); ++LevelIndex)
            {
                const FFFXCatalogFieldLevel& Level = Catalog.Levels[LevelIndex];
                LevelIndexByName.Add(Level.Level, LevelIndex);
                for (int32 Entry = 0; Entry < Level.Entries.Num(); ++Entry)
                {
                    EntriesByDefinition.FindOrAdd(Level.Entries[Entry]).Add({ Level.Level, Entry });
                }
            }
            return;
        }
        Catalog = FFFXFieldEffectCatalog();
    }
    UE_LOG(LogTemp, Warning, TEXT("[effect-catalog] %s"), *CatalogProblem);
}

TArray<FFFXEffectItemPtr> FFFXFieldEffectSection::Build() const
{
    const UFFXReplacementMap* Map = FieldEffectSectionReplacements().GetMap();
    const TFFXEffectRules<FFFXFieldEffectEntry>& Rules = FieldEffectSectionReplacements().GetFieldEffectRules();

    const FFFXEffectItemPtr Shared = MakeEffectHeading(SharedGroup);
    TArray<const FFFXCatalogFieldEffect*> Widespread;
    for (const TPair<uint64, FFFXCatalogFieldEffect>& Effect : Catalog.Definitions)
    {
        if (Effect.Value.Levels.Num() >= SharedReach) Widespread.Add(&Effect.Value);
    }
    Widespread.Sort([](const FFFXCatalogFieldEffect& A, const FFFXCatalogFieldEffect& B) { return A.Levels.Num() > B.Levels.Num(); });
    for (const FFFXCatalogFieldEffect* Effect : Widespread)
    {
        const TArray<FFFXFieldEffectEntry>& Entries = EntriesByDefinition.FindChecked(Effect->Definition);
        Shared->Children.Add(MakeFieldEffectItem(Shared->Id, *Effect, RuleNameOf(Entries, Rules), nullptr, {}, Entries));
    }

    const FFFXEffectItemPtr Rooms = MakeEffectHeading(RoomsGroup);
    const FFFXEffectItemPtr Battle = MakeEffectHeading(BattleGroup);
    TMap<FString, FFFXEffectItemPtr> Areas;
    for (const FFFXCatalogFieldLevel& Level : Catalog.Levels)
    {
        const FLevelPlace Place = PlaceOf(Level.Level);
        const FFFXEffectItemPtr& Top = Place.Group == BattleGroup ? Battle : Rooms;

        FFFXEffectItemPtr& Area = Areas.FindOrAdd(Top->Id + Place.Area);
        if (!Area) Area = Top->Children.Add_GetRef(MakeRow(Top->Id, Place.Area, FString()));

        TMap<uint64, TArray<int32>> RoomEntriesByDefinition;
        for (int32 Entry = 0; Entry < Level.Entries.Num(); ++Entry) RoomEntriesByDefinition.FindOrAdd(Level.Entries[Entry]).Add(Entry);

        const FFFXEffectItemPtr Room = Area->Children.Add_GetRef(MakeRow(Area->Id, Place.Room, FString::Printf(TEXT("%d effects"), RoomEntriesByDefinition.Num())));
        Room->Tooltip = Level.Level;
        for (const TPair<uint64, TArray<int32>>& Effect : RoomEntriesByDefinition)
        {
            TArray<FFFXFieldEffectEntry> RowEntries;
            for (const int32 Entry : Effect.Value) RowEntries.Add({ Level.Level, Entry });
            const FString RuleName = RuleNameOf(RowEntries, Rules);
            Room->Children.Add(MakeFieldEffectItem(Room->Id, Catalog.Definitions.FindChecked(Effect.Key), RuleName, &Level, Effect.Value, MoveTemp(RowEntries)));
        }
    }
    for (const TPair<FString, FFFXEffectItemPtr>& Area : Areas)
    {
        int32 Effects = 0;
        for (const FFFXEffectItemPtr& Room : Area.Value->Children) Effects += Room->Children.Num();
        Area.Value->Detail = FString::Printf(TEXT("%d rooms · %d effects"), Area.Value->Children.Num(), Effects);
    }

    TArray<FFFXEffectItemPtr> Headings = { Shared, Rooms, Battle };

    // Bot: Entries no row stands for stay listed by rule, so they can be seen and removed.
    if (Map)
    {
        const FFFXEffectItemPtr Unlisted = MakeEffectHeading(UnlistedGroup);
        for (int32 Index = 0; Index < Map->FieldEffectReplacements.Num(); ++Index)
        {
            const FFFXFieldEffectReplacement& Rule = Map->FieldEffectReplacements[Index];
            uint64 Definition;
            if (!FFXFieldEffectDefinition::TryParse(Rule.Definition, Definition)) continue;
            TArray<FFFXFieldEffectEntry> Unshown = EntriesNoRowShows(Rule);
            if (Unshown.IsEmpty()) continue;

            FFFXEffectItemPtr Row = MakeRow(Unlisted->Id, FString::Printf(TEXT("%s rule %d"), *Rule.Definition, Index),
                                            FString::Printf(TEXT("%s · %s in no room of the catalog"), *Rule.Definition, *EntryCount(Unshown.Num())));
            Row->Label = Rule.Name.IsEmpty() ? Rule.Definition : Rule.Name;
            Row->Tooltip = FString::JoinBy(Unshown, TEXT("\n"), [](const FFFXFieldEffectEntry& Entry) { return FString::Printf(TEXT("%s entry %d"), *Entry.LevelName, Entry.Entry); });
            Row->StandIn = MakeShared<FFieldEffectStandIn>(Definition, MoveTemp(Unshown), Rule.Name);
            Unlisted->Children.Add(Row);
        }
        Headings.Add(Unlisted);
    }

    Headings.RemoveAll([](const FFFXEffectItemPtr& Heading) { return Heading->Children.IsEmpty(); });
    return Headings;
}

FText FFFXFieldEffectSection::Summary() const
{
    if (!CatalogProblem.IsEmpty()) return FText::FromString(CatalogProblem);
    return FText::FromString(FString::Printf(TEXT("%d rooms and battle maps · %d definitions%s"), Catalog.Levels.Num(), Catalog.Definitions.Num(),
                                             Catalog.Unresolved.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" · %d unresolved"), Catalog.Unresolved.Num())));
}

FText FFFXFieldEffectSection::SummaryTooltip() const
{
    if (Catalog.Unresolved.IsEmpty()) return INVTEXT("A shared row sets its effect's entries in every room at once; a room row sets that room's. Each stand-in ticked spawns at them.");
    return FText::FromString(TEXT("What the catalog scan could not read:\n") + FString::Join(Catalog.Unresolved, TEXT("\n")));
}

#endif
