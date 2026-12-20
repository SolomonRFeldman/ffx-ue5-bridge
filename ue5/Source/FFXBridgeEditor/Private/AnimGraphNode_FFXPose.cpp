#include "AnimGraphNode_FFXPose.h"

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "HAL/FileManager.h"
#include "Kismet2/CompilerResultsLog.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AnimGraphNode_FFXPose)

#define LOCTEXT_NAMESPACE "FFXBridgeEditor"

namespace
{
    // Bot: Model's stance as Profile measures it, from its skeleton in the dev dump's chr_*_<model>.fxsk.
    bool BakeReference(FName Model, const UFFXSkeletonProfile& Profile, FFFXReferenceStance& Out, FString& Error)
    {
        TArray<FString> Files;
        IFileManager::Get().FindFiles(Files, *(FFXExtractPaths::Skeletons() / FString::Printf(TEXT("*_%s.fxsk"), *Model.ToString())), true, false);
        if (Files.Num() != 1)
        {
            Error = FString::Printf(TEXT("%d models named %s in the dev dump %s; run Dump FFX"), Files.Num(), *Model.ToString(), *FFXExtractPaths::Skeletons());
            return false;
        }

        FFFXModelSkeleton Skeleton;
        TArray<FFFXMeshSegment> Segments;
        FFFXSourceSkeleton SourceSkeleton;
        if (!FFFXSkeletonFile::ReadModel(FFXExtractPaths::Skeletons() / Files[0], Skeleton, Segments, Error)
            || !FFFXSourceSkeleton::Build(Profile, Skeleton, FFFXReferenceStance(), SourceSkeleton, Error)) return false;

        if (!Profile.MeasureReference(SourceSkeleton, Out.Measurement, Error))
        {
            Error = FString::Printf(TEXT("the %s skeleton profile: %s"), *Profile.GetProfileName(), *Error);
            return false;
        }
        Out.Model = Model;
        return true;
    }
}

FText UAnimGraphNode_FFXPose::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
    return LOCTEXT("FFXPoseTitle", "FFX Pose");
}

FText UAnimGraphNode_FFXPose::GetTooltipText() const
{
    return LOCTEXT("FFXPoseTooltip", "The FFX animation of the FFX actor this actor stands in for, retargeted onto this mesh. Holds the ref pose in previews.");
}

FString UAnimGraphNode_FFXPose::GetNodeCategory() const
{
    return TEXT("FFX");
}

FLinearColor UAnimGraphNode_FFXPose::GetNodeTitleColor() const
{
    return FLinearColor(0.2f, 0.45f, 0.8f);
}

void UAnimGraphNode_FFXPose::BakeDataDuringCompilation(FCompilerResultsLog& MessageLog)
{
    Node.ReferenceStance = FFFXReferenceStance();
    if (Node.ReferenceModel.IsNone()) return;

    FString Error;
    if (!Node.SourceSkeleton) Error = TEXT("Source Skeleton is empty");
    else if (BakeReference(Node.ReferenceModel, *Node.SourceSkeleton.GetDefaultObject(), Node.ReferenceStance, Error)) return;

    Node.ReferenceStance = FFFXReferenceStance();
    MessageLog.Error(*FString::Printf(TEXT("@@ can't read Reference Model %s: %s"), *Node.ReferenceModel.ToString(), *Error), this);
}

#undef LOCTEXT_NAMESPACE
