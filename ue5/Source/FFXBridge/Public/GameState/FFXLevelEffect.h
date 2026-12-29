#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXLevelTypes.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXLevelEffect.generated.h"

class AActor;
class FFFXLevelEffects;
class UFFXActor;
class UFFXLevelSubsystem;
struct FFFXLevelEffectRecord;

// One of the effects FFX placed in a level, such as a fire, smoke or a save sphere. The level subsystem gives the same one each time
// for as long as FFX has the level in, also while the effect is stopped, as it can run again. Once another level is in, it keeps its
// last place, but is stopped, on no actor and has no stand-ins.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, Within = FFXLevelSubsystem, meta = (DisplayName = "FFX Level Effect", DontUseGenericSpawnObject = "true"))
class UFFXLevelEffect final : public UObject
{
    GENERATED_BODY()

public:
    // Whether FFX still has its level in.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API bool IsPresent() const;

    // FFX's own name for its level, e.g. "map/bsil/bsil05".
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API const FString& GetLevelName() const;

    // Its entry number in its level, which an FFX Stand-In lists it by.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API int32 GetEntry() const;

    // Where FFX is in its run of it.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API EFFXLevelEffectRunState GetRunState() const;

    // Where it is, at FFX's own scale: on the stand-in that replaces the actor it is on, else where FFX has it. False until FFX has
    // placed it.
    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Transform"))
    FFXBRIDGE_API bool TryGetTransform(FTransform& Transform) const;

    // The FFX actor it is on, as a torch's flame is on whoever holds it. None while it is on none.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API UFFXActor* GetBoundActor() const;

    // The number of the bone of that actor's model it is on. False while it is on none.
    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Bound Bone"))
    FFXBRIDGE_API bool TryGetBoundBone(int32& Bone) const;

    // Whether a stand-in replaces it, so FFX's own isn't shown. A stand-in can hide FFX's and show nothing itself.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API bool IsReplaced() const;

    // The stand-ins that replace it: one, or several that together are one mod's version of it.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API TArray<AActor*> GetReplacements() const;

    // The stand-ins that add to it, from any mod, whatever replaces it.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API TArray<AActor*> GetAdditions() const;

    // Every stand-in on it: its replacements and additions.
    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Stand-Ins"))
    FFXBRIDGE_API TArray<AActor*> GetStandIns() const;

    // Bot: The bridge's: the move that takes it from FFX's actor onto what replaces that one in UE5, in the world and rigid. False
    // where nothing does.
    bool TryGetShiftOntoBody(FTransform& Shift) const;

private:
    // Bot: Makes them, keeps them to FFX's latest update and says when their level is gone.
    friend class FFFXLevelEffects;

    FString LevelName;
    int32 Entry = INDEX_NONE;
    bool bPresent = false;
    TPimplPtr<FFFXLevelEffectRecord> Record;
};
