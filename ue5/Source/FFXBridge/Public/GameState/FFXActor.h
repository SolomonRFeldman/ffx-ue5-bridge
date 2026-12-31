#pragma once

#include "ActorReplacement/FFXActorTypes.h"
#include "CoreMinimal.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXActor.generated.h"

class AActor;
class FFFXActorRoster;
class UFFXActorAnimation;
class UFFXActorLook;
class UFFXActorPoint;
class UFFXActorSubsystem;
class UFFXPartyMember;
struct FFFXActorClipRecord;
struct FFFXActorPlacement;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXActorEvent, UFFXActor*, Actor);

// One of FFX's actors: a character, a monster, a weapon in a hand or a thing in the room. The actor subsystem gives the same one
// each time for as long as FFX keeps it, and it never becomes another. Once FFX takes it away, it keeps its last model, place, look
// and animation, but does nothing and is linked to nothing: it isn't visible, swimming, babbling or replaced, isn't held and has no
// stand-ins.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, Within = FFXActorSubsystem, meta = (DisplayName = "FFX Actor", DontUseGenericSpawnObject = "true"))
class UFFXActor final : public UObject
{
    GENERATED_BODY()

public:
    // Whether FFX still has it. It may have it without drawing it.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API bool IsPresent() const;

    // Whether FFX draws it, or would, were it not replaced.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API bool IsVisible() const;

    // Its model's path, e.g. "chr/pc/c001" for Tidus.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API FString GetModel() const;

    // The party member it is, Seymour and the aeons too, whatever they wear. None for anyone else, such as a monster or a villager.
    // It stays the same for as long as the actor is kept, also once FFX took it away.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor", meta = (DisplayName = "Get Party Member"))
    FFXBRIDGE_API UFFXPartyMember* GetMember() const;

    // Where it is. Its origin is on the ground between a character's feet, or in a weapon's grip.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API FTransform GetTransform() const;

    // Where one of its model's points is, such as its head, a hand or its middle: on the stand-in that replaces it, where that has the
    // point, else on FFX's model. A point the model doesn't have is at its origin.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API FVector GetModelPoint(EFFXModelPoint Point) const;

    // How fast FFX walks or runs it, in centimetres a second.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API float GetSpeed() const;

    // Whether it swims, at the surface or below it, also while it floats in place.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API bool IsSwimming() const;

    // What its head turns to look at: another actor's head, or a bare spot. None while it looks at nothing.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API UFFXActorPoint* GetLookTarget() const;

    // How FFX colours it: its tint, opacity, petrify and colour sweep.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API UFFXActorLook* GetLook() const;

    // Whether FFX flaps its mouth at random, as it does for most speech. Not every line: a close-up's face can be acted by its
    // animation instead. It doesn't say whose line is showing.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API bool IsBabbling() const;

    // What FFX plays on it. None before FFX has played anything.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API UFFXActorAnimation* GetAnimation() const;

    // Where another actor holds it, such as a character's weapon hand. None while none does.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API UFFXActorPoint* GetHoldPoint() const;

    // The actors it holds.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API TArray<UFFXActor*> GetHeldActors() const;

    // Whether something replaces it, so FFX's own isn't shown. A mod's stand-in can hide FFX's and show nothing itself.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API bool IsReplaced() const;

    // The stand-ins that replace it: one, or several that together are one mod's version of it. In a room that lights FFX's own models
    // in UE5, that model is the replacement where no mod has one.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API TArray<AActor*> GetReplacements() const;

    // The stand-ins that add to it, from any mod, whatever replaces it.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor")
    FFXBRIDGE_API TArray<AActor*> GetAdditions() const;

    // Every stand-in on it: its replacements and additions.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor", meta = (DisplayName = "Get Stand-Ins"))
    FFXBRIDGE_API TArray<AActor*> GetStandIns() const;

    // FFX started a motion on it, also the same one again. A motion that loops by itself starts once, but in battle FFX starts a
    // fighter's idle anew each time it ends. Get Animation tells which.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Actor")
    FFFXActorEvent OnAnimationStarted;

    // It starts to swim. Not where it is swimming as it appears, as when the player swims into another room: ask Is Swimming.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Actor")
    FFFXActorEvent OnSwimStarted;

    // It no longer swims. Not as FFX takes it away.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Actor")
    FFFXActorEvent OnSwimEnded;

    // FFX starts to flap its mouth at random, as Is Babbling tells. Not where it babbles as it appears.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Actor")
    FFFXActorEvent OnBabbleStarted;

    // FFX no longer flaps its mouth. Not as FFX takes it away.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Actor")
    FFFXActorEvent OnBabbleEnded;

    // Bot: The bridge's, for what plays and places FFX's models. Slot is its place in FFX's actor array.
    int32 GetSlot() const { return Slot; }
    uint16 GetModelId() const { return ModelId; }
    // Bot: All FFX says of where the actor is; false once it is gone.
    bool TryGetPlacement(FFFXActorPlacementState& State) const;
    // Bot: Its look, its sweep heights in world Z; the last one once it is gone.
    FFFXActorLookRecord GetLookRecord() const;
    // Bot: The clip FFX shows and the frame of it; null before FFX shows one.
    const FFFXActorClipRecord* FindClip() const;
    // Bot: Not where its replacement is FFX's own model lit by UE5.
    bool IsReplacedByMod() const;
    // Bot: The actor that holds it, or null, and whether one does at Point. Safe off the game thread, as neither makes an object.
    UFFXActor* FindHolder() const;
    bool IsHeldAt(EFFXModelPoint Point) const;

private:
    // Bot: Makes them, keeps them to FFX's latest update and says when one is gone.
    friend class FFFXActorRoster;

    UFFXActor* InSlot(int32 OtherSlot) const;

    // Bot: Made when first asked for.
    UPROPERTY(Transient)
    mutable TObjectPtr<UFFXActorLook> Look;
    UPROPERTY(Transient)
    mutable TObjectPtr<UFFXActorAnimation> Animation;

    // Bot: The last ones given, given again while they are the same point.
    UPROPERTY(Transient)
    mutable TObjectPtr<UFFXActorPoint> LookTarget;
    UPROPERTY(Transient)
    mutable TObjectPtr<UFFXActorPoint> HoldPoint;

    int32 Slot = INDEX_NONE;
    uint16 ModelId = 0;
    bool bPresent = false;
    TPimplPtr<FFFXActorPlacement> Placement;
    TPimplPtr<FFFXActorClipRecord> Clip;
};
