#include "EffectCatalog/FFXSpellSection.h"

#if WITH_EDITOR

#include "Algo/Find.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXBattleSubsystem.h"
#include "GameState/FFXSpellCast.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "StandIns/FFXStandInEditor.h"

namespace
{
    const TCHAR* NotInCatalogGroup = TEXT("Stand-ins for magic ids the catalog lacks");

    // Bot: The mod's group names in their order, with the tab's label for each.
    const TPair<const TCHAR*, const TCHAR*> SpellGroupLabels[] = {
        { TEXT("Commands"),  TEXT("Party and aeon commands") },
        { TEXT("Items"),     TEXT("Items") },
        { TEXT("Monsters"),  TEXT("Monster abilities") },
        { TEXT("NoCommand"), TEXT("Magic files no command plays") },
    };


    // Bot: A spell row's rules: every stand-in listing its magic id.
    class FSpellStandIn : public TFFXKeyedStandInTarget<int32>
    {
    public:
        explicit FSpellStandIn(int32 InMagicId)
            : TFFXKeyedStandInTarget({ InMagicId }, TEXT("magic id"), TEXT("magic ids")), MagicId(InMagicId) {}

        virtual void SetStandIn(const TSoftClassPtr<AActor>& Class, bool bStandsIn) override
        {
            FFXStandInEditor::EditAuthoring([&](FFXStandInEditor& Editor) { Editor.SetSpellStandIn(MagicId, Class, bStandsIn); });
        }

    protected:
        virtual const TFFXEffectRules<int32>& Rules() const override { return UFFXReplacementSubsystem::Get().GetAuthoringSpellRules(); }
        virtual const TFFXEffectRules<int32>& PlayingRules() const override { return UFFXReplacementSubsystem::Get().GetSpellRules(); }

    private:
        int32 MagicId;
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
        Spell->StandIn = MakeShared<FSpellStandIn>(MagicId);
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
    const UFFXBattleSubsystem* Battle = FindPlaySubsystem<UFFXBattleSubsystem>();
    if (!Battle || !Battle->GetWorld()->HasBegunPlay()) return Change;

    for (const UFFXSpellCast* Cast : Battle->GetSpells())
    {
        ++PlayingByMagicId.FindOrAdd(Cast->GetMagicId());
        bool bAlreadyPlayed = false;
        PlayedMagicIds.Add(Cast->GetMagicId(), &bAlreadyPlayed);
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

    // Bot: Magic ids the catalog can't place stay listed, so they can be seen and removed.
    TArray<int32> Unlisted = UFFXReplacementSubsystem::Get().GetAuthoringSpellRules().ListedKeys().FilterByPredicate([&Listed](int32 MagicId) { return !Listed.Contains(MagicId); });
    Unlisted.Sort();
    if (!Unlisted.IsEmpty())
    {
        const FFFXEffectItemPtr Heading = Headings.Add_GetRef(MakeEffectHeading(NotInCatalogGroup));
        for (const int32 MagicId : Unlisted) Heading->Children.Add(MakeSpell(Heading->Id, MagicId, {}, false));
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
