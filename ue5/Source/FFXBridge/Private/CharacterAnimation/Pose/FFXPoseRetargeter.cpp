#include "CharacterAnimation/Pose/FFXPoseRetargeter.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Retargeter/IKRetargeter.h"

bool FFFXPoseRetargeter::EnsureInitialized(const USkeletalMesh* SourceMesh, const USkeletalMesh* TargetMesh, const UIKRetargeter* Retargeter)
{
    if (!Processor.WasInitializedWithTheseAssets(SourceMesh, TargetMesh, Retargeter))
    {
        Asset = Retargeter;

        Profile = FRetargetProfile();
        Profile.FillProfileWithAssetSettings(Retargeter);

        FRetargetInitParameters Params;
        Params.SourceSkeletalMesh = SourceMesh;
        Params.TargetSkeletalMesh = TargetMesh;
        Params.RetargeterAsset    = Retargeter;
        Params.CustomProfile      = &Profile;
        Params.bSuppressWarnings  = false;
        Processor.Initialize(Params);
    }

    return Processor.IsInitialized();
}

const TArray<FTransform>& FFFXPoseRetargeter::Retarget(TArray<FTransform>& SourceGlobalPose, float DeltaTime, FPoseContext& Output)
{
    Processor.ApplySourceScaleToPose(SourceGlobalPose);
    Processor.OnAnimGraphEvaluateAnyThread(Output);

    FRetargetRunParameters Params;
    Params.SourceGlobalPose    = &SourceGlobalPose;
    Params.Profile             = &Profile;
    Params.OverrideSetsToApply = Asset->GetOverrideSetsToApply();
    Params.Variables           = &RuntimeVariables;
    Params.BoundCurveValues    = &BoundCurveValues;
    Params.DeltaTime           = DeltaTime;
    Params.LOD                 = Output.AnimInstanceProxy->GetLODLevel();

    return Processor.RunRetargeter(Params);
}
