#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Pose/FFXTargetPoseWriter.h"
#include "FFXClipAnimInstance.generated.h"

class FFFXClothRig;
class FFFXPoseSource;
class UIKRetargeter;

// Plays a pose source on the mesh in place of an anim graph.
USTRUCT()
struct FFXBRIDGE_API FFFXClipAnimInstanceProxy : public FAnimInstanceProxy
{
    GENERATED_BODY()

    FFFXClipAnimInstanceProxy() = default;
    explicit FFFXClipAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

    virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
    virtual void Update(float DeltaSeconds) override;
    virtual bool Evaluate(FPoseContext& Output) override;

private:
    TSharedPtr<FFFXPoseSource> Source;
    const UIKRetargeter* Retargeter = nullptr;
    FFFXTargetPoseWriter Writer;
    TArray<FTransform> SourceLocalPose;
    TSharedPtr<FFFXClothRig> Cloth;
};

template<>
struct TStructOpsTypeTraits<FFFXClipAnimInstanceProxy> : public TStructOpsTypeTraitsBase2<FFFXClipAnimInstanceProxy>
{
    enum { WithCopy = false };
};

// Drives a skeletal mesh from an FFX actor's animations.
UCLASS(Transient, NotBlueprintable)
class FFXBRIDGE_API UFFXClipAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    // Bot: A null retargeter copies the source pose onto same-named bones.
    void SetPoseSource(TSharedRef<FFFXPoseSource> InSource, UIKRetargeter* InRetargeter);

    // Bot: Simulated over the source's pose; null for none.
    void SetCloth(TSharedPtr<FFFXClothRig> InCloth);

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
    friend struct FFFXClipAnimInstanceProxy;

    UPROPERTY(Transient)
    TObjectPtr<UIKRetargeter> Retargeter;

    TSharedPtr<FFFXClothRig> Cloth;

    TSharedPtr<FFFXPoseSource> Source;
};
