#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Templates/SubclassOf.h"
#include "FFXActorAnimationComponent.generated.h"

class FDataValidationContext;
class UFFXSkeletonProfile;
class UIKRetargeter;

// Plays this actor's FFX animations on Target Mesh.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXActorAnimationComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXActorAnimationComponent();

    // The skeletal mesh FFX's animations play on. Its Anim Class is replaced in play.
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (UseComponentPicker, AllowedClasses = "/Script/Engine.SkeletalMeshComponent"))
    FComponentReference TargetMesh;

    // The skeleton profile FFX's animations play on. Use the one your Retargeter's source IK rig was built on.
    UPROPERTY(EditAnywhere, NoClear, Category = "FFX")
    TSubclassOf<UFFXSkeletonProfile> SourceSkeleton;

    // Retargets FFX's animations onto Target Mesh. Leave empty to copy them onto bones with the same names.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftObjectPtr<UIKRetargeter> Retargeter;

    virtual void BeginPlay() override;

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    void DriveTargetMesh(const FFFXActorHandle& FfxActor);

#if WITH_EDITOR
    void AnnounceCheck() const;
#endif
};
