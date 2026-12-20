#include "StandIns/FFXStandInAnimationCheck.h"

#if WITH_EDITOR

#include "ActorReplacement/FFXRetargetSourceCheck.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Retargeter/IKRetargeter.h"

namespace
{
    // Bot: The Blueprint's generated class for a component template, the actor's class for an instance. Templates can
    // sit on the Blueprint's skeleton class, which has no components of its own.
    UClass* ActorClassOf(const UActorComponent& Component)
    {
        const AActor* Actor = Component.GetTypedOuter<AActor>();
        UClass* Class = Actor ? Actor->GetClass() : Component.GetTypedOuter<UClass>();
        const UBlueprint* Blueprint = Class ? UBlueprint::GetBlueprintFromClass(Class) : nullptr;
        return Blueprint && Blueprint->GeneratedClass ? Blueprint->GeneratedClass.Get() : Class;
    }

    TArray<const FFFXAnimNode_Pose*> PoseNodesOf(const UClass* AnimClass)
    {
        TArray<const FFFXAnimNode_Pose*> Nodes;
        const UAnimBlueprintGeneratedClass* Generated = Cast<UAnimBlueprintGeneratedClass>(AnimClass);
        if (!Generated) return Nodes;

        const UObject* Defaults = Generated->GetDefaultObject();
        for (const FStructProperty* Property : Generated->GetAnimNodeProperties())
        {
            if (Property->Struct->IsChildOf(FFFXAnimNode_Pose::StaticStruct()))
            {
                Nodes.Add(Property->ContainerPtrToValuePtr<FFFXAnimNode_Pose>(Defaults));
            }
        }
        return Nodes;
    }

    // Bot: False with Error empty when the model isn't dumped.
    bool LoadDumpedSkeleton(const FString& ModelPath, FFFXModelSkeleton& Out, FString& Error)
    {
        const FString File = FFXExtractPaths::Skeleton(ModelPath);
        if (!IFileManager::Get().FileExists(*File)) return false;

        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes, *File);
        return FFFXSkeletonFile::ParseSkeleton(Bytes, File, Out, Error);
    }

    // Bot: With no retargeter the clips copy onto target bones by name, as FFFXTargetPoseWriter does.
    bool SharesBoneName(const USkeletalMesh& Mesh, const FFFXSourceSkeleton& Skeleton)
    {
        const FReferenceSkeleton& Target = Mesh.GetRefSkeleton();
        for (int32 Bone = 0; Bone < Target.GetNum(); ++Bone)
        {
            if (Skeleton.FindBone(Target.GetBoneName(Bone)) != INDEX_NONE) return true;
        }
        return false;
    }

    TArray<FString> ProblemsWith(const FFFXAnimNode_Pose& Node, const USkeletalMesh& Mesh, const FFFXModelSkeleton& Model)
    {
        if (!Node.SourceSkeleton) return { TEXT("FFX Pose's Source Skeleton is empty") };

        const UFFXSkeletonProfile& Profile = *Node.SourceSkeleton.GetDefaultObject();
        FFFXSourceSkeleton Skeleton;
        FString Error;
        if (!FFFXSourceSkeleton::Build(Profile, Model, Node.ReferenceStance, Skeleton, Error)) return { FString::Printf(TEXT("the %s skeleton: %s"), *Profile.GetProfileName(), *Error) };

        TArray<FString> Problems = Node.Retargeter ? FFXRetargetSourceCheck::FindProblems(*Node.Retargeter, Skeleton) : TArray<FString>();
        if (!Node.Retargeter && !SharesBoneName(Mesh, Skeleton))
        {
            Problems.Add(FString::Printf(TEXT("%s shares no bone names with it, so FFX Pose needs a Retargeter"), *Mesh.GetName()));
        }
        for (FString& Problem : Problems) Problem = FString::Printf(TEXT("the %s skeleton: %s"), *Profile.GetProfileName(), *Problem);
        return Problems;
    }
}

FFXStandInAnimationCheck::FResult FFXStandInAnimationCheck::Check(const UActorComponent& StandIn, TConstArrayView<FString> Models)
{
    FResult Result;
    const UClass* ActorClass = ActorClassOf(StandIn);
    if (!ActorClass || !ActorClass->IsChildOf<AActor>()) return Result;

    TArray<const USkeletalMeshComponent*> Meshes;
    AActor::GetActorClassDefaultComponents(TSubclassOf<AActor>(const_cast<UClass*>(ActorClass)), Meshes);
    if (!Meshes.ContainsByPredicate([](const USkeletalMeshComponent* Mesh) { return !PoseNodesOf(Mesh->AnimClass.Get()).IsEmpty(); }))
    {
        return Result;
    }

    for (const FString& ModelPath : Models)
    {
        FFFXModelSkeleton Model;
        FString Error;
        if (!LoadDumpedSkeleton(ModelPath, Model, Error))
        {
            if (Error.IsEmpty()) Result.Unverified.Add(ModelPath);
            else Result.Problems.Add(FString::Printf(TEXT("%s: %s"), *ModelPath, *Error));
            continue;
        }

        for (const USkeletalMeshComponent* Mesh : Meshes)
        {
            const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
            for (const FFFXAnimNode_Pose* Node : PoseNodesOf(Mesh->AnimClass.Get()))
            {
                if (!Asset)
                {
                    Result.Problems.Add(FString::Printf(TEXT("%s runs FFX Pose but has no skeletal mesh"), *Mesh->GetName()));
                    continue;
                }
                for (const FString& Problem : ProblemsWith(*Node, *Asset, Model))
                {
                    Result.Problems.Add(FString::Printf(TEXT("%s on %s, %s"), *ModelPath, *Mesh->GetName(), *Problem));
                }
            }
        }
    }
    return Result;
}

#endif
