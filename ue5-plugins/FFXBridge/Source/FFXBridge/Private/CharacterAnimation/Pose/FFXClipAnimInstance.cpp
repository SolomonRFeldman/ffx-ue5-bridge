#include "CharacterAnimation/Pose/FFXClipAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "CharacterAnimation/Pose/FFXPoseSource.h"
#include "Components/SkeletalMeshComponent.h"
#include "Retargeter/IKRetargeter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXClipAnimInstance)

void FFFXClipAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
    FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

    const UFFXClipAnimInstance* Instance = CastChecked<UFFXClipAnimInstance>(InAnimInstance);
    if (Instance->Source != Source)
    {
        Source = Instance->Source;
        Writer.ResetWarnings();
    }
    Retargeter = Instance->Retargeter;

    if (Source) Source->PreUpdate();
}

void FFFXClipAnimInstanceProxy::Update(float DeltaSeconds)
{
    Writer.Advance(DeltaSeconds);
    if (Source) Source->Update(DeltaSeconds);
}

bool FFFXClipAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
    const USkeletalMesh* TargetMesh = GetSkelMeshComponent()->GetSkeletalMeshAsset();
    if (!Source || !Writer.EnsureReady(Source->GetMesh(), TargetMesh, Retargeter) || !Source->Evaluate(SourceLocalPose))
    {
        Output.ResetToRefPose();
        return true;
    }

    Writer.Write(SourceLocalPose, Output);
    return true;
}

void UFFXClipAnimInstance::SetPoseSource(TSharedRef<FFFXPoseSource> InSource, UIKRetargeter* InRetargeter)
{
    Source     = MoveTemp(InSource);
    Retargeter = InRetargeter;
}

FAnimInstanceProxy* UFFXClipAnimInstance::CreateAnimInstanceProxy()
{
    return new FFFXClipAnimInstanceProxy(this);
}

void UFFXClipAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
    delete static_cast<FFFXClipAnimInstanceProxy*>(InProxy);
}
