#include "CharacterSource/FFXSourceAssets.h"

#if WITH_EDITOR

#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"
#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Materials/Material.h"
#include "MeshDescription.h"
#include "Misc/Paths.h"
#include "StaticToSkeletalMeshConverter.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/Package.h"

namespace
{
    constexpr EObjectFlags AssetFlags = RF_Public | RF_Standalone;

    template <typename T>
    T* NewAsset(const FString& Folder, const FString& Name)
    {
        UPackage* Package = CreatePackage(*(Folder / Name));
        return NewObject<T>(Package, *Name, AssetFlags);
    }

    void RegisterAsset(UObject& Asset)
    {
        FAssetRegistryModule::AssetCreated(&Asset);
        Asset.GetPackage()->SetDirtyFlag(false);
    }
}

USkeletalMesh* FFXSourceAssets::CreateSkeletalMesh(const FString& Folder, const TCHAR* Name, const FReferenceSkeleton& RefSkeleton, const FMeshDescription& Geometry,
                                                  FName MaterialSlot)
{
    const FSkeletalMaterial Material(UMaterial::GetDefaultMaterial(MD_Surface), MaterialSlot, MaterialSlot);
    FStaticToSkeletalMeshConverter::FInitializationParams Params;
    Params.Materials = MakeArrayView(&Material, 1);

    USkeleton*     Skeleton = NewAsset<USkeleton>(Folder, FString(TEXT("SK_")) + Name);
    USkeletalMesh* Mesh     = NewAsset<USkeletalMesh>(Folder, FString(TEXT("SKM_")) + Name);

    const FMeshDescription* Descriptions[] = { &Geometry };
    FStaticToSkeletalMeshConverter::InitializeSkeletalMeshFromMeshDescriptions(Mesh, Descriptions, RefSkeleton, Params);

    Mesh->SetSkeleton(Skeleton);
    Skeleton->MergeAllBonesToBoneTree(Mesh, /*bShowProgress*/ false);
    Skeleton->SetPreviewMesh(Mesh);

    RegisterAsset(*Skeleton);
    RegisterAsset(*Mesh);
    return Mesh;
}

UAnimSequence* FFXSourceAssets::CreateAnimation(const FString& Folder, const FString& AssetName, USkeletalMesh& PreviewMesh)
{
    UAnimSequence* Anim = NewAsset<UAnimSequence>(Folder, AssetName);
    Anim->SetSkeleton(PreviewMesh.GetSkeleton());
    Anim->SetPreviewMesh(&PreviewMesh);
    RegisterAsset(*Anim);
    return Anim;
}

void FFXSourceAssets::WriteAnimation(UAnimSequence& Anim, const FFFXMotionClipSampler& Sampler, const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton)
{
    const int32 KeyCount = Sampler.GetFrameCount() + 1;

    TArray<TArray<FVector>> Positions, Scales;
    TArray<TArray<FQuat>>   Rotations;
    Positions.SetNum(Skeleton.GetNum());
    Rotations.SetNum(Skeleton.GetNum());
    Scales.SetNum(Skeleton.GetNum());

    TArray<FTransform> JointPose, Pose;
    for (int32 Key = 0; Key < KeyCount; ++Key)
    {
        const int32 Frame = Key % Sampler.GetFrameCount();
        Sampler.SampleJointPose(Frame, Frame, 0.0f, JointPose);
        PoseMapper.LocalPose(JointPose, Pose);
        for (int32 Bone = 0; Bone < Pose.Num(); ++Bone)
        {
            Positions[Bone].Add(Pose[Bone].GetTranslation());
            Rotations[Bone].Add(Pose[Bone].GetRotation());
            Scales[Bone].Add(Pose[Bone].GetScale3D());
        }
    }

    IAnimationDataController& Controller = Anim.GetController();
    Controller.OpenBracket(FText::FromString(Anim.GetName()), false);
    Controller.InitializeModel();
    Controller.RemoveAllBoneTracks(false);
    Controller.SetFrameRate(FFrameRate(FMath::RoundToInt32(FFFXMotionClip::FramesPerSecond), 1), false);
    Controller.SetNumberOfFrames(FFrameNumber(Sampler.GetFrameCount()), false);

    for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone)
    {
        const FName BoneName = Skeleton.GetBoneName(Bone);
        Controller.AddBoneCurve(BoneName, false);
        Controller.SetBoneTrackKeys(BoneName, Positions[Bone], Rotations[Bone], Scales[Bone], false);
    }

    Controller.NotifyPopulated();
    Controller.CloseBracket(false);
    Anim.GetPackage()->SetDirtyFlag(false);
}

void FFXSourceAssets::Remove(UObject* Asset)
{
    if (!Asset) return;

    if (GEditor) GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseAllEditorsForAsset(Asset);
    FAssetRegistryModule::AssetDeleted(Asset);

    UPackage* Package = Asset->GetPackage();
    Asset->Rename(*MakeUniqueObjectName(GetTransientPackage(), Asset->GetClass(), Asset->GetFName()).ToString(), GetTransientPackage(),
                  REN_DontCreateRedirectors | REN_NonTransactional);
    Asset->ClearFlags(AssetFlags);
    Asset->MarkAsGarbage();
    Package->SetDirtyFlag(false);
}

void FFXSourceAssets::RemoveFolder(const FString& Folder, const FString& Root)
{
    IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
    for (FString Path = Folder; Path.StartsWith(Root + TEXT("/")) && Registry.RemovePath(Path); Path = FPaths::GetPath(Path)) {}
}

#endif
