#include "EffectCatalog/FFXSpellSection.h"

#if WITH_EDITOR

#include "Algo/Find.h"
#include "Engine/Engine.h"
#include "Replacement/FFXReplacementMap.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Replacement/FFXRuleEdits.h"

namespace
{
    const TCHAR* NotInCatalogGroup = TEXT("Rules for magic ids the catalog lacks");

    // Bot: The mod's group names in their order, with the tab's label for each.
    const TPair<const TCHAR*, const TCHAR*> SpellGroupLabels[] = {
        { TEXT("Commands"),  TEXT("Party and aeon commands") },
        { TEXT("Items"),     TEXT("Items") },
        { TEXT("Monsters"),  TEXT("Monster abilities") },
        { TEXT("NoCommand"), TEXT("Magic files no command plays") },
    };

    UFFXReplacementSubsystem& SpellSectionReplacements() { return *GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>(); }

    // Bot: A spell row's rules: every spell rule for its magic id.
    class FSpellStandIn : public TFFXKeyedStandInTarget<int32>
    {
    public:
        FSpellStandIn(int32 InMagicId, FString InName)
            : TFFXKeyedStandInTarget({ InMagicId }, TEXT("magic id"), TEXT("magic ids")), MagicId(InMagicId), Name(MoveTemp(InName)) {}

        virtual void SetStandIn(const TSoftClassPtr<AActor>& ReplacedBy, bool bSpawns) override
        {
            SpellSectionReplacements().EditMap([&](UFFXReplacementMap& Map)
            {
                return bSpawns ? FFXSpellRuleEdits::AddStandIn(Map, MagicId, Name, ReplacedBy) : FFXSpellRuleEdits::RemoveStandIn(Map, MagicId, ReplacedBy);
            });
        }

        virtual void HideOnly() override
        {
            SpellSectionReplacements().EditMap([this](UFFXReplacementMap& Map) { return FFXSpellRuleEdits::HideOnly(Map, MagicId, Name); });
        }

        virtual void Remove() override
        {
            SpellSectionReplacements().EditMap([this](UFFXReplacementMap& Map) { return FFXSpellRuleEdits::Remove(Map, MagicId); });
        }

    protected:
        virtual const TFFXEffectRules<int32>& Rules() const override { return SpellSectionReplacements().GetSpellRules(); }

    private:
        int32 MagicId;
        FString Name;
    };

    FFFXEffectItemPtr MakeSpell(const FString& ParentId, int32 MagicId, const TArray<FString>& Names, bool bHasFile)
    {
        const FString MagicLabel = FString::Printf(TEXT("magic %d"), MagicId);
        const FString Name = Names.IsEmpty() ? MagicLabel : Names[0];

        FFFXEffectItemPtr Spell = MakeShared<FFFXEffectItem>();
        Spell->Id = FString::Printf(TEXT("%s/%d"), *ParentId, MagicId);
        Spell->Label = Name;
        Spell->Detail = Names.IsEmpty() ? MagicLabel : FString::Printf(TEXT("%s · %s"), *MagicLabel, *FString::Join(Names, TEXT(", ")));
        if (!bHasFile) Spell->Detail += FString::Printf(TEXT(" · no magic_%04d.dll"), MagicId);
        Spell->LiveKey = MagicId;
        Spell->StandIn = MakeShared<FSpellStandIn>(MagicId, Name);
        return Spell;
    }
}

FText FFFXSpellSection::SearchHint() const
{
    return INVTEXT("Search spells by name or magic id, e.g. Fira, Holy, magic 82");
}

FText FFFXSpellSection::DetailHeader() const
{
    return INVTEXT("Magic id · FFX's names");
}

TArray<FString> FFFXSpellSection::ExpandedAtStart() const
{
    return { SpellGroupLabels[0].Value };
}

void FFFXSpellSection::Reload()
{
    CatalogProblem.Reset();
    if (FFFXSpellCatalog::Load(Catalog, CatalogProblem))
    {
        const FFFXCatalogSpell* Unknown = Catalog.Spells.FindByPredicate([](const FFFXCatalogSpell& Spell)
        {
            return !Algo::FindBy(SpellGroupLabels, Spell.Group, [](const TPair<const TCHAR*, const TCHAR*>& Group) { return FString(Group.Key); });
        });
        if (!Unknown) return;

        CatalogProblem = FString::Printf(TEXT("The spell catalog puts magic %d in group '%s', which this editor doesn't know; run Dump FFX with this mod build."),
                                         Unknown->MagicId, *Unknown->Group);
        Catalog = FFFXSpellCatalog();
    }
    UE_LOG(LogTemp, Warning, TEXT("[effect-catalog] %s"), *CatalogProblem);
}

FFFXEffectLiveChange FFFXSpellSection::ReadLive()
{
    PlayingByMagicId.Reset();

    FFFXEffectLiveChange Change;
    const UFFXSpellHub* Hub = FindPlaySubsystem<UFFXSpellHub>();
    if (!Hub) return Change;

    for (const FFFXSpellCast& Cast : Hub->GetCasts())
    {
        ++PlayingByMagicId.FindOrAdd(Cast.MagicId);
        bool bAlreadyPlayed = false;
        PlayedMagicIds.Add(Cast.MagicId, &bAlreadyPlayed);
        Change.bNewlyPlayed |= !bAlreadyPlayed;
    }
    return Change;
}

TArray<FFFXEffectItemPtr> FFFXSpellSection::Build() const
{
    TArray<FFFXEffectItemPtr> Headings;
    TMap<FString, FFFXEffectItemPtr> HeadingByGroup;
    for (const TPair<const TCHAR*, const TCHAR*>& Group : SpellGroupLabels)
    {
        HeadingByGroup.Add(Group.Key, Headings.Add_GetRef(MakeEffectHeading(Group.Value)));
    }

    TSet<int32> Listed;
    for (const FFFXCatalogSpell& Spell : Catalog.Spells)
    {
        const FFFXEffectItemPtr& Heading = HeadingByGroup.FindChecked(Spell.Group);
        Heading->Children.Add(MakeSpell(Heading->Id, Spell.MagicId, Spell.Names, Spell.bHasFile));
        Listed.Add(Spell.MagicId);
    }

    // Bot: Rules the catalog can't place stay listed, so they can be seen and removed.
    TSortedMap<int32, FString> Unlisted;
    if (const UFFXReplacementMap* Map = SpellSectionReplacements().GetMap())
    {
        for (const FFFXSpellReplacement& Rule : Map->SpellReplacements)
        {
            if (!Listed.Contains(Rule.MagicId)) Unlisted.Add(Rule.MagicId, Rule.Name);
        }
    }
    if (!Unlisted.IsEmpty())
    {
        const FFFXEffectItemPtr Heading = Headings.Add_GetRef(MakeEffectHeading(NotInCatalogGroup));
        for (const TPair<int32, FString>& Rule : Unlisted)
        {
            Heading->Children.Add(MakeSpell(Heading->Id, Rule.Key, Rule.Value.IsEmpty() ? TArray<FString>() : TArray<FString>{ Rule.Value }, false));
        }
    }

    Headings.RemoveAll([](const FFFXEffectItemPtr& Heading) { return Heading->Children.IsEmpty(); });
    return Headings;
}

FText FFFXSpellSection::Summary() const
{
    if (!CatalogProblem.IsEmpty()) return FText::FromString(CatalogProblem);
    return FText::FromString(FString::Printf(TEXT("%d magic ids%s"), Catalog.Spells.Num(),
                                             Catalog.Unresolved.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" · %d unresolved"), Catalog.Unresolved.Num())));
}

FText FFFXSpellSection::SummaryTooltip() const
{
    if (Catalog.Unresolved.IsEmpty()) return INVTEXT("Rows light up while FFX plays them. A spell's rule replaces it whoever casts it.");
    return FText::FromString(TEXT("What the catalog scan found but could not read:\n") + FString::Join(Catalog.Unresolved, TEXT("\n")));
}

#endif
