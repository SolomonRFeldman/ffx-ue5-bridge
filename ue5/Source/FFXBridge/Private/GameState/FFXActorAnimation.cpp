#include "GameState/FFXActorAnimation.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "CharacterAnimation/Motion/FFXActorClip.h"
#include "CharacterAnimation/Motion/FFXMotionKey.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameState/FFXActor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorAnimation)

FString UFFXActorAnimation::GetMotion() const
{
    const FFFXActorClipRecord* Clip = GetOuterUFFXActor()->FindClip();
    return Clip ? FFXMotionKey::Of(Clip->Start.MotionId) : FString();
}

float UFFXActorAnimation::GetFrame() const
{
    const FFFXActorClipRecord* Clip = GetOuterUFFXActor()->FindClip();
    return Clip ? Clip->Start.MotionOffset + Clip->Shown.Frame : 0.0f;
}

int32 UFFXActorAnimation::GetFrameCount() const
{
    const FFFXActorClipRecord* Clip = GetOuterUFFXActor()->FindClip();
    return Clip ? Clip->Start.MotionFrames : 0;
}

UAnimSequenceBase* UFFXActorAnimation::GetReplacement() const
{
    for (const AActor* StandIn : GetOuterUFFXActor()->GetReplacements())
    {
        TInlineComponentArray<USkeletalMeshComponent*> Meshes(StandIn);
        for (const USkeletalMeshComponent* Mesh : Meshes)
        {
            const UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
            const FFFXAnimNode_Pose* PoseNode = AnimInstance ? FFFXAnimNode_Pose::FindIn(*AnimInstance) : nullptr;
            if (const UAnimSequenceBase* Animation = PoseNode ? PoseNode->GetReplacementAnimation() : nullptr) return const_cast<UAnimSequenceBase*>(Animation);
        }
    }
    return nullptr;
}
