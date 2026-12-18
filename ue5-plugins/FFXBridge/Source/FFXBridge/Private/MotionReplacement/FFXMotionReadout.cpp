#include "MotionReplacement/FFXMotionReadout.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "CharacterAnimation/Motion/FFXMotionKey.h"
#include "CharacterAnimation/Motion/FFXMotionNameTable.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "Components/SkeletalMeshComponent.h"
#include "Debug/DebugDrawService.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMotionReadout)

namespace
{
    TAutoConsoleVariable<bool> CVarShowMotions(
        TEXT("ffx.ShowMotions"), false,
        TEXT("Writes the FFX motion each actor plays over it, the frame it is at and how many it has, and the animation replacing it. Motion keys are what an FFX Motion Set lists."));

    constexpr double HeadHeight = 200.0;
}

bool UFFXMotionReadout::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXMotionReadout::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    DrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &UFFXMotionReadout::Draw));
}

void UFFXMotionReadout::Deinitialize()
{
    UDebugDrawService::Unregister(DrawHandle);
    Super::Deinitialize();
}

void UFFXMotionReadout::Draw(UCanvas* Canvas, APlayerController* PlayerController)
{
    if (!CVarShowMotions.GetValueOnGameThread() || !Canvas) return;

    const UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    if (!Hub) return;

    for (const FFFXActorHandle& Actor : Hub->GetActors())
    {
        FFFXActorPlacementState Placement;
        FFFXActorClipRecord Clip;
        if (!Hub->TryGetPlacement(Actor, Placement) || !Placement.bDrawn || !Hub->TryGetClip(Actor, Clip)) continue;

        const FVector Screen = Canvas->Project(Placement.Transform.GetLocation() + FVector::UpVector * HeadHeight, false);
        if (Screen.Z <= 0.0) continue;

        FString Line = FString::Printf(TEXT("%s %s  frame %d of %d"), *FFXMotionKey::Of(Clip.Start.MotionId), *NameOf(Clip.Start.MotionId),
                                       Clip.Start.MotionOffset + FMath::FloorToInt32(Clip.Shown.Frame), Clip.Start.MotionFrames);
        const UAnimSequenceBase* Animation = ReplacingAnimation(*Hub, Actor);
        if (Animation) Line += TEXT("  ") + Animation->GetName();

        Canvas->SetDrawColor(Animation ? FColor::Green : FColor::White);
        Canvas->DrawText(GEngine->GetMediumFont(), Line, Screen.X, Screen.Y);
    }
}

const UAnimSequenceBase* UFFXMotionReadout::ReplacingAnimation(const UFFXActorHub& Hub, const FFFXActorHandle& FfxActor)
{
    for (const AActor* StandIn : Hub.GetReplacingActors(FfxActor))
    {
        TInlineComponentArray<USkeletalMeshComponent*> Meshes(StandIn);
        for (const USkeletalMeshComponent* Mesh : Meshes)
        {
            const UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
            const FFFXAnimNode_Pose* PoseNode = AnimInstance ? FFFXAnimNode_Pose::FindIn(*AnimInstance) : nullptr;
            if (const UAnimSequenceBase* Animation = PoseNode ? PoseNode->GetReplacingAnimation() : nullptr) return Animation;
        }
    }
    return nullptr;
}

FString UFFXMotionReadout::NameOf(int32 MotionId)
{
    if (!Names)
    {
        Names = MakeShared<FFFXMotionNameTable>();
        FString Error;
        if (!Names->Load(FFXExtractPaths::MotionNames(), Error)) UE_LOG(LogTemp, Warning, TEXT("[motions] no motion names: %s"), *Error);
    }
    return Names->Find(MotionId);
}
