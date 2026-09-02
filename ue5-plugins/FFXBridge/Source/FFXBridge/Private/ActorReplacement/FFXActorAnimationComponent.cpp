#include "ActorReplacement/FFXActorAnimationComponent.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXRetargetSourceCheck.h"
#include "CharacterAnimation/Pose/FFXActorPoseSource.h"
#include "CharacterAnimation/Pose/FFXClipAnimInstance.h"
#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Retargeter/IKRetargeter.h"

#if WITH_EDITOR
#include "ActorReplacement/FFXActorAnimationValidation.h"
#include "FFXEditorNotify.h"
#include "Misc/DataValidation.h"
#endif

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorAnimationComponent)

UFFXActorAnimationComponent::UFFXActorAnimationComponent()
    : SourceSkeleton(UFFXVanillaSkeletonProfile::StaticClass())
{
}

void UFFXActorAnimationComponent::BeginPlay()
{
    Super::BeginPlay();

    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    const FFFXActorHandle FfxActor = Hub ? Hub->GetBoundActor(GetOwner()) : FFFXActorHandle();
    if (FfxActor.IsSet()) DriveTargetMesh(FfxActor);
}

void UFFXActorAnimationComponent::DriveTargetMesh(const FFFXActorHandle& FfxActor)
{
    if (TargetMesh.ComponentProperty.IsNone() && TargetMesh.PathToComponent.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-animation] %s: Target Mesh is empty"), *GetNameSafe(GetOwner()));
        return;
    }

    USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(TargetMesh.GetComponent(GetOwner()));
    if (!Mesh)
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-animation] %s: Target Mesh isn't a skeletal mesh component on this actor"), *GetNameSafe(GetOwner()));
        return;
    }

    if (!Mesh->GetSkeletalMeshAsset())
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-animation] %s: Target Mesh %s has no skeletal mesh"), *GetNameSafe(GetOwner()), *Mesh->GetName());
        return;
    }

    if (!SourceSkeleton)
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-animation] %s: Source Skeleton is empty"), *GetNameSafe(GetOwner()));
        return;
    }

    UIKRetargeter* LoadedRetargeter = Retargeter.LoadSynchronous();
    if (!Retargeter.IsNull() && !LoadedRetargeter)
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-animation] %s: can't load Retargeter %s"), *GetNameSafe(GetOwner()), *Retargeter.ToString());
        return;
    }

    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    const UFFXSkeletonProfile* Profile = SourceSkeleton.GetDefaultObject();
    const TSharedPtr<const FFFXCharacterSource> Source = Hub->GetCharacterSource(FfxActor.ModelId, *Profile);
    if (!Source) return;

    const TArray<FString> Problems = LoadedRetargeter ? FFXRetargetSourceCheck::FindProblems(*LoadedRetargeter, Source->Skeleton) : TArray<FString>();
    if (!Problems.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-animation] %s: Retargeter %s doesn't fit %s's %s skeleton: %s"), *GetNameSafe(GetOwner()),
               *LoadedRetargeter->GetName(), *FFXModelPath::Describe(FfxActor.ModelId), *Profile->GetProfileName(), *FString::Join(Problems, TEXT("; ")));
        return;
    }

    const TSharedPtr<FFFXActorPoseSource> PoseSource = Hub->MakePoseSource(FfxActor, *Profile);
    if (!PoseSource) return;

    Mesh->SetAnimInstanceClass(UFFXClipAnimInstance::StaticClass());
    CastChecked<UFFXClipAnimInstance>(Mesh->GetAnimInstance())->SetPoseSource(PoseSource.ToSharedRef(), LoadedRetargeter);
}

#if WITH_EDITOR

void UFFXActorAnimationComponent::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);

    const FName Property = Event.GetMemberPropertyName();
    const bool bChecked = Property == GET_MEMBER_NAME_CHECKED(UFFXActorAnimationComponent, SourceSkeleton)
                       || Property == GET_MEMBER_NAME_CHECKED(UFFXActorAnimationComponent, Retargeter)
                       || Property == GET_MEMBER_NAME_CHECKED(UFFXActorAnimationComponent, TargetMesh);

    // Bot: Edits reach the Blueprint's template and then each instance; the hub spawns from the template.
    if (bChecked && IsTemplate()) AnnounceCheck();
}

void UFFXActorAnimationComponent::AnnounceCheck() const
{
    const UClass* ActorClass = FFXActorAnimationValidation::ActorClassOf(*this);
    if (!ActorClass) return;

    const FFFXAnimationCheck Check = FFXActorAnimationValidation::Check(*ActorClass, SourceSkeleton.GetDefaultObject(), Retargeter.LoadSynchronous(), TargetMesh.ComponentProperty);
    const FString Actor = ActorClass->GetName();
    for (const FString& Problem : Check.Problems) UE_LOG(LogTemp, Error, TEXT("[actor-animation] %s: %s"), *Actor, *Problem);

    if (!Check.Problems.IsEmpty())
    {
        const FString More = Check.Problems.Num() > 1 ? FString::Printf(TEXT(" (+%d more in the Output Log)"), Check.Problems.Num() - 1) : FString();
        FFXEditorNotify::Show(FString::Printf(TEXT("%s can't animate as %s%s"), *Actor, *Check.Problems[0], *More), false);
    }
    else if (!Check.Unverified.IsEmpty())
    {
        FFXEditorNotify::Show(FString::Printf(TEXT("%s: can't check %s until it's dumped. Run Dump Actors while the game is open."), *Actor, *FString::Join(Check.Unverified, TEXT(", "))), false);
    }
    else if (!Check.Fits.IsEmpty())
    {
        FFXEditorNotify::Show(FString::Printf(TEXT("%s works for %s."), *Actor, *FString::Join(Check.Fits, TEXT(", "))), true);
    }
    else
    {
        UE_LOG(LogTemp, Display, TEXT("[actor-animation] %s isn't in the ReplacementMap yet, so there's nothing to check its Source Skeleton against"), *Actor);
    }
}

EDataValidationResult UFFXActorAnimationComponent::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    const UClass* ActorClass = FFXActorAnimationValidation::ActorClassOf(*this);
    if (!ActorClass) return Result;

    const FFFXAnimationCheck Check = FFXActorAnimationValidation::Check(*ActorClass, SourceSkeleton.GetDefaultObject(), Retargeter.LoadSynchronous(), TargetMesh.ComponentProperty);
    for (const FString& Problem : Check.Problems) Context.AddError(FText::FromString(Problem));
    for (const FString& Model : Check.Unverified)
    {
        Context.AddWarning(FText::FromString(FString::Printf(TEXT("%s isn't dumped, so Source Skeleton and Retargeter can't be checked. Run Dump Actors while the game is open."), *Model)));
    }

    if (!Check.Problems.IsEmpty()) return EDataValidationResult::Invalid;
    return Check.Fits.IsEmpty() ? Result : CombineDataValidationResults(Result, EDataValidationResult::Valid);
}

#endif
