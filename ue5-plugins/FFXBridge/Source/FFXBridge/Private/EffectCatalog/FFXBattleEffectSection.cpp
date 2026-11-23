#include "EffectCatalog/FFXBattleEffectSection.h"

#if WITH_EDITOR

#include "Effects/FFXBattleEffectKey.h"
#include "Replacement/FFXRuleEdits.h"

namespace
{
    namespace EffectKey = FFXBattleEffectKey;

    const FString EveryModelGroup   = TEXT("Every model");
    const FString SeenGroup         = TEXT("Seen in battle");
    const FString BattleCommonGroup = TEXT("Battle common");
    const TCHAR*  SeenDetail        = TEXT("Seen in battle");
    const TCHAR*  PerTargetDetail   = TEXT("A copy on each target");

    // Bot: Groups in this order; the mod names weapon groups by owner, then "Other weapons", "Aeons" and "Monsters".
    const TCHAR* GroupOrder[] = {
        TEXT("Every model"), TEXT("Tidus"), TEXT("Yuna"), TEXT("Auron"), TEXT("Kimahri"), TEXT("Wakka"), TEXT("Lulu"),
        TEXT("Rikku"), TEXT("Other weapons"), TEXT("Aeons"), TEXT("Monsters"), TEXT("Seen in battle"), TEXT("Battle common"),
    };

    constexpr uint16 WeaponKind = 4;

    FString RoleLabel(EFFXBattleEffectRole Role) { return UEnum::GetDisplayValueAsText(Role).ToString(); }

    // Bot: A battle effect row's rules: those listing any of its keys, one for a model's or battle common's row, every
    // listed model's for an every-model row. BroaderKey is the model's Hit or Trail row when the number plays as one,
    // whose rules spawn alongside.
    class FBattleStandIn : public TFFXKeyedStandInTarget<int32>
    {
    public:
        FBattleStandIn(TArray<int32> InKeys, TOptional<int32> InBroaderKey, FString InName)
            : TFFXKeyedStandInTarget(MoveTemp(InKeys), TEXT("model"), TEXT("models")), BroaderKey(InBroaderKey), Name(MoveTemp(InName)) {}

        virtual FString Describe() const override
        {
            TArray<FString> Parts{ TFFXKeyedStandInTarget::Describe() };
            Parts.Append(Broader());
            return FString::Join(Parts, TEXT(" · "));
        }

        virtual FText InheritedLabel() const override
        {
            const TArray<FString> Parts = Broader();
            if (Parts.IsEmpty()) return INVTEXT("FFX's effect");
            return FText::FromString(TEXT("↳ ") + FString::Join(Parts, TEXT(" · ")));
        }

        virtual void SetStandIn(const TSoftClassPtr<AActor>& ReplacedBy, bool bSpawns) override
        {
            Replacements().EditMap([&](UFFXReplacementMap& Map)
            {
                return bSpawns ? FFXBattleEffectRuleEdits::AddStandIn(Map, Keys, Name, ReplacedBy) : FFXBattleEffectRuleEdits::RemoveStandIn(Map, Keys, Name, ReplacedBy);
            });
        }

        virtual void HideOnly() override
        {
            Replacements().EditMap([this](UFFXReplacementMap& Map) { return FFXBattleEffectRuleEdits::HideOnly(Map, Keys, Name); });
        }

        virtual void Remove() override
        {
            Replacements().EditMap([this](UFFXReplacementMap& Map) { return FFXBattleEffectRuleEdits::Remove(Map, Keys); });
        }

    protected:
        virtual const TFFXEffectRules<int32>& Rules() const override { return Replacements().GetBattleEffectRules(); }

    private:
        // Bot: e.g. "NS_FFXHitBurst, from chr/wep/w007's hit".
        TArray<FString> Broader() const
        {
            if (!BroaderKey) return {};

            TArray<FFFXEffectRule> Covering;
            for (const FFFXEffectRule& Rule : Rules().At(*BroaderKey))
            {
                if (Rule.bEnabled) Covering.Add(Rule);
            }
            if (Covering.IsEmpty()) return {};
            return { FString::Printf(TEXT("%s, from %s"), *FFXEffectRule::Describe(Covering), *EffectKey::DescribeRuleKey(*BroaderKey)) };
        }

        TOptional<int32> BroaderKey;
        FString Name;
    };

    // Bot: RowKey lights the row while FFX plays it and names its rules: the one key of a model's or battle common's row,
    // the every-model row of an every-model one.
    FFFXEffectItemPtr MakeBattleEffectItem(const FString& ParentId, const FString& Label, const FString& Detail, int32 RowKey,
                                           TArray<int32> Keys, TOptional<int32> BroaderKey = {})
    {
        FFFXEffectItemPtr Effect = MakeShared<FFFXEffectItem>();
        Effect->Id = ParentId + TEXT("/") + Label;
        Effect->Label = Label;
        Effect->Detail = Detail;
        Effect->LiveKey = RowKey;
        Effect->StandIn = MakeShared<FBattleStandIn>(MoveTemp(Keys), BroaderKey, EffectKey::DescribeRuleKey(RowKey));
        return Effect;
    }

    // Bot: One number of a model, from the catalog or seen playing: a hit when either says so.
    struct FModelNumber
    {
        EFFXBattleEffectRole Role = EFFXBattleEffectRole::Number;
        TArray<FString> Details;
        TSet<FString> PlayedBy;
    };

    struct FModelRows
    {
        FString Group;
        TArray<FString> Names;
        TSet<EFFXBattleEffectRole> Roles;
        TSortedMap<int32, FModelNumber> Numbers;
    };

    FFFXEffectItemPtr MakeModel(uint16 ModelId, const FModelRows& Rows)
    {
        FFFXEffectItemPtr Model = MakeShared<FFFXEffectItem>();
        Model->Id = FString::Printf(TEXT("model/%04X"), ModelId);
        Model->Label = EffectKey::DescribeSource(ModelId);
        Model->Detail = FString::Join(Rows.Names, TEXT(", "));
        Model->Tooltip = Model->Detail;

        for (const EFFXBattleEffectRole Role : { EFFXBattleEffectRole::Hit, EFFXBattleEffectRole::Trail })
        {
            if (!Rows.Roles.Contains(Role)) continue;
            const int32 Key = EffectKey::Pack(ModelId, Role, 0);
            Model->Children.Add(MakeBattleEffectItem(Model->Id, RoleLabel(Role), FString::Printf(TEXT("Whatever number it plays as its %s"), *RoleLabel(Role).ToLower()),
                                                     Key, { Key }));
        }
        for (const TPair<int32, FModelNumber>& Number : Rows.Numbers)
        {
            const EFFXBattleEffectRole Role = Number.Value.Role;
            const FString Label = Role == EFFXBattleEffectRole::Number ? FString::Printf(TEXT("effNo %d"), Number.Key)
                                                                       : FString::Printf(TEXT("effNo %d (%s)"), Number.Key, *RoleLabel(Role).ToLower());
            const int32 Key = EffectKey::Pack(ModelId, EFFXBattleEffectRole::Number, Number.Key);
            const TOptional<int32> BroaderKey = Role == EFFXBattleEffectRole::Number ? TOptional<int32>() : EffectKey::Pack(ModelId, Role, 0);
            FFFXEffectItemPtr Effect = MakeBattleEffectItem(Model->Id, Label, FString::Join(Number.Value.Details, TEXT("; ")), Key, { Key }, BroaderKey);
            TArray<FString> PlayedBy = Number.Value.PlayedBy.Array();
            PlayedBy.Sort();
            if (!PlayedBy.IsEmpty()) Effect->Tooltip = TEXT("Played by ") + FString::Join(PlayedBy, TEXT(", "));
            Model->Children.Add(Effect);
        }
        return Model;
    }

    int32 GroupRank(const FString& Group)
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(GroupOrder); ++Index)
        {
            if (Group == GroupOrder[Index]) return Index;
        }
        return UE_ARRAY_COUNT(GroupOrder);
    }
}

FText FFFXBattleEffectSection::SearchHint() const
{
    return INVTEXT("Search effects, models or names, e.g. Caladbolg, m117, Poison");
}

FText FFFXBattleEffectSection::DetailHeader() const
{
    return INVTEXT("FFX's names");
}

TArray<FString> FFFXBattleEffectSection::ExpandedAtStart() const
{
    return { EveryModelGroup };
}

void FFFXBattleEffectSection::Reload()
{
    CatalogProblem.Reset();
    if (!FFFXBattleEffectCatalog::Load(Catalog, CatalogProblem))
    {
        UE_LOG(LogTemp, Warning, TEXT("[effect-catalog] %s"), *CatalogProblem);
    }
    Seen.Load();
}

FFFXEffectLiveChange FFFXBattleEffectSection::ReadLive()
{
    PlayingByKey.Reset();

    FFFXEffectLiveChange Change;
    const UFFXBattleEffectHub* Hub = FindPlaySubsystem<UFFXBattleEffectHub>();
    if (!Hub) return Change;

    for (const FFFXBattleEffect& Effect : Hub->GetEffects())
    {
        Change.bRowsAdded |= Seen.Add(EffectKey::Pack(Effect.Source, Effect.Role, Effect.EffNo));

        TSet<int32> Keys;
        for (const int32 RuleKey : EffectKey::RuleKeysOf(Effect.Source, Effect.Role, Effect.EffNo))
        {
            Keys.Add(RuleKey);
            Keys.Add(EffectKey::EveryModelRowOf(RuleKey));
        }
        for (const int32 RuleKey : Keys)
        {
            ++PlayingByKey.FindOrAdd(RuleKey);
            bool bAlreadyPlayed = false;
            PlayedKeys.Add(RuleKey, &bAlreadyPlayed);
            Change.bNewlyPlayed |= !bAlreadyPlayed;
        }
    }
    return Change;
}

TArray<FFFXEffectItemPtr> FFFXBattleEffectSection::Build() const
{
    TArray<FFFXEffectItemPtr> Groups;
    auto GroupNamed = [&Groups](const FString& Label) -> FFFXEffectItemPtr
    {
        const FFFXEffectItemPtr* Found = Groups.FindByPredicate([&Label](const FFFXEffectItemPtr& Group) { return Group->Label == Label; });
        return Found ? *Found : Groups.Add_GetRef(MakeEffectHeading(Label));
    };

    const FFFXEffectItemPtr Every = GroupNamed(EveryModelGroup);

    TSortedMap<uint16, FModelRows> Models;
    for (const FFFXCatalogEffectModel& Model : Catalog.Models)
    {
        FModelRows& Rows = Models.FindOrAdd(Model.ModelId);
        Rows.Group = Model.Group;
        Rows.Names = Model.Names;
        Rows.Roles.Add(EFFXBattleEffectRole::Hit);
        if (Model.ModelId >> 12 == WeaponKind) Rows.Roles.Add(EFFXBattleEffectRole::Trail);
        for (const FFFXCatalogBattleEffect& Effect : Model.Effects)
        {
            FModelNumber& Number = Rows.Numbers.FindOrAdd(Effect.EffNo);
            if (Effect.Role != EFFXBattleEffectRole::Number) Number.Role = Effect.Role;
            Number.Details.AddUnique(Effect.Name);
            if (Effect.bDrawsPerTarget) Number.Details.AddUnique(PerTargetDetail);
            Number.PlayedBy.Append(Effect.PlayedBy);
        }
    }

    TSortedMap<int32, TArray<FString>> Common;
    for (const FFFXCatalogCommonEffect& Effect : Catalog.BattleCommon)
    {
        TArray<FString>& Names = Common.Add(Effect.EffNo, Effect.Names);
        if (Effect.bDrawsPerTarget) Names.Add(PerTargetDetail);
    }

    for (const int32 Identity : Seen.Get())
    {
        const uint16 Source = EffectKey::SourceOf(Identity);
        const EFFXBattleEffectRole Role = EffectKey::RoleOf(Identity);
        const int32 EffNo = EffectKey::EffNoOf(Identity);
        if (Source == EffectKey::BattleCommon)
        {
            if (!Common.Contains(EffNo)) Common.Add(EffNo, { SeenDetail });
            continue;
        }

        FModelRows& Rows = Models.FindOrAdd(Source);
        if (Rows.Group.IsEmpty()) Rows.Group = SeenGroup;
        if (Role != EFFXBattleEffectRole::Number) Rows.Roles.Add(Role);

        FModelNumber& Number = Rows.Numbers.FindOrAdd(EffNo);
        if (Role != EFFXBattleEffectRole::Number) Number.Role = Role;
        if (Number.Details.IsEmpty()) Number.Details.Add(SeenDetail);
    }

    // Bot: An every-model row lists the key on every model with a row for it.
    for (const FFFXCatalogBattleEffect& Effect : Catalog.EveryModel)
    {
        const bool bRole = Effect.Role != EFFXBattleEffectRole::Number;
        TArray<int32> Keys;
        for (const TPair<uint16, FModelRows>& Model : Models)
        {
            const bool bHasRow = bRole ? Model.Value.Roles.Contains(Effect.Role) : Model.Value.Numbers.Contains(Effect.EffNo);
            if (bHasRow) Keys.Add(EffectKey::Pack(Model.Key, Effect.Role, bRole ? 0 : Effect.EffNo));
        }
        if (Keys.IsEmpty()) continue;

        const FString Detail = FString::Printf(TEXT("%s · %d models"), *Effect.Name, Keys.Num());
        const int32 RowKey = EffectKey::EveryModelRowOf(Keys[0]);
        Every->Children.Add(MakeBattleEffectItem(Every->Id, bRole ? RoleLabel(Effect.Role) : FString::Printf(TEXT("effNo %d"), Effect.EffNo), Detail,
                                                 RowKey, MoveTemp(Keys)));
    }

    for (const TPair<uint16, FModelRows>& Model : Models) GroupNamed(Model.Value.Group)->Children.Add(MakeModel(Model.Key, Model.Value));

    const FFFXEffectItemPtr BattleCommon = GroupNamed(BattleCommonGroup);
    for (const TPair<int32, TArray<FString>>& Effect : Common)
    {
        const int32 OwnKey = EffectKey::Pack(EffectKey::BattleCommon, EFFXBattleEffectRole::Number, Effect.Key);
        BattleCommon->Children.Add(MakeBattleEffectItem(BattleCommon->Id, FString::Printf(TEXT("effNo %d (0x%02X)"), Effect.Key, Effect.Key),
                                                        FString::Join(Effect.Value, TEXT("; ")), OwnKey, { OwnKey }));
    }

    Groups.StableSort([](const FFFXEffectItemPtr& A, const FFFXEffectItemPtr& B) { return GroupRank(A->Label) < GroupRank(B->Label); });
    return Groups;
}

FText FFFXBattleEffectSection::Summary() const
{
    if (!CatalogProblem.IsEmpty()) return FText::FromString(CatalogProblem);
    return FText::FromString(FString::Printf(TEXT("%d models · %d battle common numbers · %d seen in battle · %d rule keys%s"),
                                             Catalog.Models.Num(), Catalog.BattleCommon.Num(), Seen.Get().Num(),
                                             GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->GetBattleEffectRules().NumKeys(),
                                             Catalog.Unresolved.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" · %d unresolved"), Catalog.Unresolved.Num())));
}

FText FFFXBattleEffectSection::SummaryTooltip() const
{
    if (Catalog.Unresolved.IsEmpty())
    {
        return INVTEXT("Rows light up while FFX plays them. An Every model row sets every model's at once; a model's Hit or Trail row covers the numbers it plays as one.");
    }
    return FText::FromString(TEXT("What the catalog scan found but could not read:\n") + FString::Join(Catalog.Unresolved, TEXT("\n")));
}

#endif
