#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "StandIns/FFXStandInClaims.h"
#include "UObject/SoftObjectPtr.h"

class AActor;
class UBlueprint;
class UFFXStandInComponent;

// Bot: Edits the authoring root's stand-in Blueprints, as the catalogs' Replaced By checklists show them: ticking a
// Blueprint adds the key to its own claims (adding its FFX Stand-In component when it has none), unticking takes it
// off. A key's stand-ins add up, each spawning its own; with none left FFX's own shows. Only the root's own Blueprints
// stand in. Each edit compiles and saves what changed, republishes, and shows a toast when anything failed.
class FFXBRIDGE_API FFXStandInEditor
{
public:
    static void EditAuthoring(TFunctionRef<void(FFXStandInEditor&)> Edit);

    void SetModelStandIn(const FString& Model, const TSoftClassPtr<AActor>& Class, bool bStandsIn);

    void SetFieldEffectStandIn(const TArray<FFFXFieldEffectEntry>& Entries, const TSoftClassPtr<AActor>& Class, bool bStandsIn);
    void SetSpellStandIn(int32 MagicId, const TSoftClassPtr<AActor>& Class, bool bStandsIn);

    // Bot: Keys are FFXBattleEffectKey rule keys.
    void SetBattleEffectStandIn(const TArray<int32>& Keys, const TSoftClassPtr<AActor>& Class, bool bStandsIn);

private:
    // Bot: Root is a mount root (FFXModLoadOrder::Roots).
    explicit FFXStandInEditor(FString InRoot);

    void Commit();

    // Bot: Key edits of one claims list (FFXStandInEditor.cpp's families).
    template <typename TFamily> void SetStandIn(const TArray<typename TFamily::FKey>& Keys, const TSoftClassPtr<AActor>& Class, bool bStandsIn);

    // Bot: The component on Class's Blueprint in the root that this edits, made when bCreate; null, logged, when there
    // is none or the Blueprint can't be edited.
    UFFXStandInComponent* OwnComponent(const TSoftClassPtr<AActor>& Class, bool bCreate);

    UBlueprint* BlueprintInRoot(const TSoftClassPtr<AActor>& Class);
    UFFXStandInComponent* ComponentOn(UBlueprint& Blueprint, bool bCreate);
    void Touch(UFFXStandInComponent& Component);
    void Fail(const FString& Reason);

    FString Root;
    TSet<UBlueprint*> Touched;
    TArray<FString> Failures;
};

#endif
