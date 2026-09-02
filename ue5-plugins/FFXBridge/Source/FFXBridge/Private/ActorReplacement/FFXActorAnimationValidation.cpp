#include "ActorReplacement/FFXActorAnimationValidation.h"

#if WITH_EDITOR

#include "ActorReplacement/FFXRetargetSourceCheck.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "Components/ActorComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/Engine.h"
#include "Engine/InheritableComponentHandler.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Replacement/FFXReplacementMap.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Retargeter/IKRetargeter.h"

namespace
{
    TArray<FString> ModelsReplacedBy(const UClass& ActorClass)
    {
        TArray<FString> Models;
        const UFFXReplacementMap* Map = GEngine ? GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->GetMap() : nullptr;
        if (!Map) return Models;

        const FSoftObjectPath ClassPath(&ActorClass);
        for (const FFFXActorReplacement& Replacement : Map->ActorReplacements)
        {
            if (Replacement.ReplacedBy.ToSoftObjectPath() == ClassPath) Models.AddUnique(Replacement.Model);
        }
        return Models;
    }

    // Bot: Error is set when the dump exists but does not read.
    bool LoadDumpedSkeleton(const FString& ModelPath, FFFXModelSkeleton& Out, FString& Error)
    {
        const FString File = FFXExtractPaths::Skeleton(ModelPath);
        if (!IFileManager::Get().FileExists(*File)) return false;

        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes, *File);
        return FFFXSkeletonFile::ParseSkeleton(Bytes, File, Out, Error);
    }

    // Bot: A Blueprint's skeletal mesh component template named Variable, an override in a child Blueprint
    // first; null for a native or unresolvable component.
    const USkeletalMeshComponent* TemplateMeshComponent(const UClass& ActorClass, FName Variable)
    {
        for (const UClass* Owner = &ActorClass; const UBlueprintGeneratedClass* OwnerClass = Cast<UBlueprintGeneratedClass>(Owner); Owner = Owner->GetSuperClass())
        {
            const USCS_Node* const* Node = OwnerClass->SimpleConstructionScript
                ? OwnerClass->SimpleConstructionScript->GetAllNodes().FindByPredicate([Variable](const USCS_Node* Found) { return Found->GetVariableName() == Variable; })
                : nullptr;
            if (!Node) continue;

            const UActorComponent* Template = (*Node)->ComponentTemplate;
            for (const UClass* Child = &ActorClass; Child != Owner; Child = Child->GetSuperClass())
            {
                UInheritableComponentHandler* Overrides = const_cast<UBlueprintGeneratedClass*>(CastChecked<UBlueprintGeneratedClass>(Child))->GetInheritableComponentHandler();
                if (const UActorComponent* Override = Overrides ? Overrides->GetOverridenComponentTemplate(FComponentKey(*Node)) : nullptr)
                {
                    Template = Override;
                    break;
                }
            }
            return Cast<USkeletalMeshComponent>(Template);
        }
        return nullptr;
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

    void CheckModel(const FString& ModelPath, const UFFXSkeletonProfile& Profile, const UIKRetargeter* Retargeter, const USkeletalMesh* TargetMesh, FFFXAnimationCheck& Out)
    {
        FFFXModelSkeleton Model;
        FFFXSourceSkeleton Skeleton;
        FString Error;

        if (!LoadDumpedSkeleton(ModelPath, Model, Error))
        {
            if (Error.IsEmpty()) Out.Unverified.Add(ModelPath);
            else Out.Problems.Add(FString::Printf(TEXT("%s: %s"), *ModelPath, *Error));
            return;
        }
        if (!FFFXSourceSkeleton::Build(Profile, Model, Skeleton, Error))
        {
            Out.Problems.Add(FString::Printf(TEXT("%s: %s"), *ModelPath, *Error));
            return;
        }

        TArray<FString> RigProblems = Retargeter ? FFXRetargetSourceCheck::FindProblems(*Retargeter, Skeleton) : TArray<FString>();
        if (!Retargeter && TargetMesh && !SharesBoneName(*TargetMesh, Skeleton))
        {
            RigProblems.Add(FString::Printf(TEXT("Target Mesh %s shares no bone names with the source skeleton, so it needs a Retargeter"), *TargetMesh->GetName()));
        }
        for (const FString& Problem : RigProblems)
        {
            Out.Problems.Add(FString::Printf(TEXT("%s, %s skeleton: %s"), *ModelPath, *Profile.GetProfileName(), *Problem));
        }
        if (RigProblems.IsEmpty()) Out.Fits.Add(ModelPath);
    }
}

const UClass* FFXActorAnimationValidation::ActorClassOf(const UActorComponent& Component)
{
    const AActor* Actor = Component.GetTypedOuter<AActor>();
    const UClass* Class = Actor ? Actor->GetClass() : Component.GetTypedOuter<UClass>();

    // Bot: Component templates can sit on the Blueprint's skeleton class, which no ReplacementMap names.
    const UBlueprint* Blueprint = Class ? UBlueprint::GetBlueprintFromClass(Class) : nullptr;
    return Blueprint && Blueprint->GeneratedClass ? Blueprint->GeneratedClass.Get() : Class;
}

FFFXAnimationCheck FFXActorAnimationValidation::Check(const UClass& ActorClass, const UFFXSkeletonProfile* Profile, const UIKRetargeter* Retargeter, FName TargetMeshVariable)
{
    const USkeletalMeshComponent* TargetComponent = TargetMeshVariable.IsNone() ? nullptr : TemplateMeshComponent(ActorClass, TargetMeshVariable);
    const USkeletalMesh* TargetMesh = TargetComponent ? TargetComponent->GetSkeletalMeshAsset() : nullptr;

    FFFXAnimationCheck Result;
    for (const FString& ModelPath : ModelsReplacedBy(ActorClass))
    {
        if (!Profile) Result.Problems.Add(FString::Printf(TEXT("%s: Source Skeleton is empty"), *ModelPath));
        else if (TargetMeshVariable.IsNone()) Result.Problems.Add(FString::Printf(TEXT("%s: Target Mesh is empty"), *ModelPath));
        else if (TargetComponent && !TargetMesh) Result.Problems.Add(FString::Printf(TEXT("%s: Target Mesh %s has no skeletal mesh"), *ModelPath, *TargetMeshVariable.ToString()));
        else CheckModel(ModelPath, *Profile, Retargeter, TargetMesh, Result);
    }
    return Result;
}

#endif
