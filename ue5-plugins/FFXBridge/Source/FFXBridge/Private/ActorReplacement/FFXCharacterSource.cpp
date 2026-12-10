#include "ActorReplacement/FFXCharacterSource.h"

#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterExtract/FFXRuntimeSkeleton.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/Package.h"

TSharedPtr<FFFXCharacterSource> FFFXCharacterSource::Build(TSharedRef<FFFXMotionClipLibrary> Library, const UFFXSkeletonProfile& Profile,
                                                             const FFFXReferenceStance& Reference, FString& Error)
{
    const FFFXModelSkeleton& Model = Library->GetModel();

    TSharedPtr<FFFXCharacterSource> Source = MakeShared<FFFXCharacterSource>();
    if (!FFFXSourceSkeleton::Build(Profile, Model, Reference, Source->Skeleton, Error)) return nullptr;

    Source->SourceMesh = FFFXRuntimeSkeleton::Build(Source->Skeleton.RuntimeJoints(), GetTransientPackage());

    Source->PoseMapper = MakeShared<FFFXSourcePoseMapper>(Model.Joints, Source->Skeleton);
    Source->Library    = MoveTemp(Library);
    return Source;
}
