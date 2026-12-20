#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class FFFXMotionClipSampler;
class FFFXSourcePoseMapper;
class UAnimSequence;
class UObject;
class USkeletalMesh;
struct FMeshDescription;
struct FReferenceSkeleton;

// Bot: Builds the source library's assets in memory, each in its own package. They are registered with
// the asset registry so editors list them, and left clean so nothing offers to save them.
namespace FFXSourceAssets
{
    // Bot: SK_<Name> and SKM_<Name> in Folder: Geometry, whose one material slot is MaterialSlot,
    // skinned to RefSkeleton.
    USkeletalMesh* CreateSkeletalMesh(const FString& Folder, const TCHAR* Name, const FReferenceSkeleton& RefSkeleton, const FMeshDescription& Geometry,
                                      FName MaterialSlot);

    UAnimSequence* CreateAnimation(const FString& Folder, const FString& AssetName, USkeletalMesh& PreviewMesh);

    // Bot: Replaces Anim's keys with one per FFX frame plus a closing copy of frame 0, so it loops as
    // the live retarget plays it: Sampler's joint pose mapped by PoseMapper onto Skeleton, the skeleton it maps onto.
    void WriteAnimation(UAnimSequence& Anim, const FFFXMotionClipSampler& Sampler, const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton);

    // Bot: Undoes a Create: closes the asset's editors, drops it from the asset registry and moves it
    // out of its package, so its name is free to create again, for garbage collection to take.
    void Remove(UObject* Asset);

    // Bot: Drops Folder, and each ancestor below Root it leaves empty, from the asset registry's folder
    // list so the Content Browser stops showing them. The registry keeps folders that still hold assets.
    void RemoveFolder(const FString& Folder, const FString& Root);
}

#endif
