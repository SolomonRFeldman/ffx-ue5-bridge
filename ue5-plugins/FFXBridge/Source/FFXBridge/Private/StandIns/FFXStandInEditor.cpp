#include "StandIns/FFXStandInEditor.h"

#if WITH_EDITOR

#include "Effects/FFXBattleEffectKey.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "FFXEditorNotify.h"
#include "FileHelpers.h"
#include "GameFramework/Actor.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Mods/FFXModLoadOrder.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "StandIns/FFXStandInComponent.h"
#include "StandIns/FFXStandInSummary.h"

namespace
{
    struct FModelFamily
    {
        using FKey = FString;
        static TArray<FKey>& Keys(FFFXStandInClaims& Claims) { return Claims.Models; }
        static const TArray<FKey>& Keys(const FFFXStandInClaims& Claims) { return Claims.Models; }
    };

    struct FFieldEffectFamily
    {
        using FKey = FFFXFieldEffectEntry;
        static TArray<FKey>& Keys(FFFXStandInClaims& Claims) { return Claims.FieldEffectEntries; }
        static const TArray<FKey>& Keys(const FFFXStandInClaims& Claims) { return Claims.FieldEffectEntries; }
    };

    struct FSpellFamily
    {
        using FKey = int32;
        static TArray<FKey>& Keys(FFFXStandInClaims& Claims) { return Claims.SpellMagicIds; }
        static const TArray<FKey>& Keys(const FFFXStandInClaims& Claims) { return Claims.SpellMagicIds; }
    };

    struct FBattleEffectFamily
    {
        using FKey = FFFXBattleEffectRuleKey;
        static TArray<FKey>& Keys(FFFXStandInClaims& Claims) { return Claims.BattleEffects; }
        static const TArray<FKey>& Keys(const FFFXStandInClaims& Claims) { return Claims.BattleEffects; }
    };

    TArray<FFFXBattleEffectRuleKey> RuleKeysOf(const TArray<int32>& Keys)
    {
        TArray<FFFXBattleEffectRuleKey> Effects;
        for (const int32 Key : Keys) Effects.Add(FFXBattleEffectKey::ToRuleKey(Key));
        return Effects;
    }

    template <typename T>
    void RemoveEach(TArray<T>& From, const TArray<T>& Keys)
    {
        From.RemoveAll([&Keys](const T& Each) { return Keys.Contains(Each); });
    }

    template <typename T>
    void AddEach(TArray<T>& Into, const TArray<T>& Keys)
    {
        for (const T& Key : Keys) Into.AddUnique(Key);
    }

    UBlueprint* BlueprintOf(const UFFXStandInComponent& Component)
    {
        return UBlueprint::GetBlueprintFromClass(Cast<UBlueprintGeneratedClass>(Component.GetOuter()));
    }
}

void FFXStandInEditor::EditAuthoring(TFunctionRef<void(FFXStandInEditor&)> Edit)
{
    FFXStandInEditor Editor(UFFXReplacementSubsystem::Get().GetAuthoringRoot());
    Edit(Editor);
    Editor.Commit();
}

FFXStandInEditor::FFXStandInEditor(FString InRoot) : Root(MoveTemp(InRoot)) {}

UBlueprint* FFXStandInEditor::BlueprintInRoot(const TSoftClassPtr<AActor>& Class)
{
    const FSoftObjectPath ClassPath = Class.ToSoftObjectPath();
    if (!FFXModLoadOrder::IsInRoot(ClassPath, Root))
    {
        Fail(FString::Printf(TEXT("%s isn't in /%s; make a child Blueprint of it there to stand in with it"), *ClassPath.ToString(), *Root));
        return nullptr;
    }

    UClass* Loaded = Class.LoadSynchronous();
    UBlueprint* Blueprint = Loaded ? UBlueprint::GetBlueprintFromClass(Loaded) : nullptr;
    if (!Blueprint) Fail(FString::Printf(TEXT("%s isn't a Blueprint that loads"), *ClassPath.ToString()));
    return Blueprint;
}

UFFXStandInComponent* FFXStandInEditor::ComponentOn(UBlueprint& Blueprint, bool bCreate)
{
    if (Blueprint.Status == BS_Error)
    {
        Fail(FString::Printf(TEXT("%s doesn't compile; fix it before editing its stand-in"), *Blueprint.GetPathName()));
        return nullptr;
    }

    USimpleConstructionScript* Construction = Blueprint.SimpleConstructionScript;
    if (!Construction)
    {
        Fail(FString::Printf(TEXT("%s isn't an actor Blueprint"), *Blueprint.GetPathName()));
        return nullptr;
    }
    for (const USCS_Node* Node : Construction->GetAllNodes())
    {
        if (!Node->ComponentClass || !Node->ComponentTemplate)
        {
            Fail(FString::Printf(TEXT("%s has a component whose class is missing; it isn't saved, so that component isn't lost"), *Blueprint.GetPathName()));
            return nullptr;
        }
    }
    const UClass* Parent = Blueprint.ParentClass.Get();
    if (Parent && FFXStandInSummary::Of(*Parent))
    {
        Fail(FString::Printf(TEXT("%s inherits stand-in claims from its parent class, so its claims are edited on the Blueprint, not here"), *Blueprint.GetPathName()));
        return nullptr;
    }
    for (USCS_Node* Node : Construction->GetAllNodes())
    {
        if (UFFXStandInComponent* Existing = Cast<UFFXStandInComponent>(Node->ComponentTemplate)) return Existing;
    }

    if (!bCreate)
    {
        Fail(FString::Printf(TEXT("%s's stand-in claims don't come from an FFX Stand-In component of its own; edit them on the Blueprint"), *Blueprint.GetPathName()));
        return nullptr;
    }
    USCS_Node* Node = Construction->CreateNode(UFFXStandInComponent::StaticClass(), TEXT("FFXStandIn"));
    Construction->AddNode(Node);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(&Blueprint);
    Touched.Add(&Blueprint);
    return Cast<UFFXStandInComponent>(Node->ComponentTemplate);
}

UFFXStandInComponent* FFXStandInEditor::OwnComponent(const TSoftClassPtr<AActor>& Class, bool bCreate)
{
    UBlueprint* Blueprint = BlueprintInRoot(Class);
    return Blueprint ? ComponentOn(*Blueprint, bCreate) : nullptr;
}

void FFXStandInEditor::Touch(UFFXStandInComponent& Component)
{
    Component.Modify();
    if (UBlueprint* Blueprint = BlueprintOf(Component)) Touched.Add(Blueprint);
}

void FFXStandInEditor::Fail(const FString& Reason)
{
    Failures.Add(Reason);
    UE_LOG(LogTemp, Error, TEXT("FFXBridge: [stand-ins] %s"), *Reason);
}

template <typename TFamily>
void FFXStandInEditor::SetStandIn(const TArray<typename TFamily::FKey>& Keys, const TSoftClassPtr<AActor>& Class, bool bStandsIn)
{
    UFFXStandInComponent* Component = OwnComponent(Class, bStandsIn);
    if (!Component) return;

    Touch(*Component);
    bStandsIn ? AddEach(TFamily::Keys(Component->Claims), Keys) : RemoveEach(TFamily::Keys(Component->Claims), Keys);
}

void FFXStandInEditor::SetModelStandIn(const FString& Model, const TSoftClassPtr<AActor>& Class, bool bStandsIn)
{
    SetStandIn<FModelFamily>({ Model }, Class, bStandsIn);
}

void FFXStandInEditor::SetFieldEffectStandIn(const TArray<FFFXFieldEffectEntry>& Entries, const TSoftClassPtr<AActor>& Class, bool bStandsIn)
{
    SetStandIn<FFieldEffectFamily>(Entries, Class, bStandsIn);
}

void FFXStandInEditor::SetSpellStandIn(int32 MagicId, const TSoftClassPtr<AActor>& Class, bool bStandsIn)
{
    SetStandIn<FSpellFamily>({ MagicId }, Class, bStandsIn);
}

void FFXStandInEditor::SetBattleEffectStandIn(const TArray<int32>& Keys, const TSoftClassPtr<AActor>& Class, bool bStandsIn)
{
    SetStandIn<FBattleEffectFamily>(RuleKeysOf(Keys), Class, bStandsIn);
}

void FFXStandInEditor::Commit()
{
    TArray<UPackage*> Packages;
    for (UBlueprint* Blueprint : Touched)
    {
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        Packages.Add(Blueprint->GetOutermost());
    }
    if (!Packages.IsEmpty() && !UEditorLoadingAndSavingUtils::SavePackages(Packages, false))
    {
        Fail(TEXT("saving the stand-in Blueprints failed; their edits apply until the editor closes"));
    }
    Touched.Reset();
    UFFXReplacementSubsystem::Get().Publish();

    if (Failures.IsEmpty()) return;
    const FString More = Failures.Num() > 1 ? FString::Printf(TEXT(" (+%d more in the Output Log)"), Failures.Num() - 1) : FString();
    FFXEditorNotify::Show(Failures[0] + More, false);
}

#endif
