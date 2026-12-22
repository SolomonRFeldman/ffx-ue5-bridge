#pragma once

#include "CoreMinimal.h"
#include "glTFRuntimeParser.h"
#include "UObject/Object.h"
#include "FFXRealizedMeshFactory.generated.h"

class UglTFRuntimeAsset;
class USkeletalMesh;

// Bot: Turns prepared LODs into skeletal meshes with glTFRuntime's async build, which fills the mesh on its own thread
// and finishes it on the game thread. Its callback names no request, so builds run one at a time.
UCLASS()
class UFFXRealizedMeshFactory : public UObject
{
    GENERATED_BODY()

public:
    using FDone = TUniqueFunction<void(USkeletalMesh* Mesh)>;

    // Bot: Starts glTFRuntime's parser, whose first start in a process takes a quarter of a second. Meshes go in Outer.
    bool Start(UObject* Outer);

    // Bot: Done runs on the game thread, with null when glTFRuntime couldn't build the mesh (its errors are in the log).
    void Build(FglTFRuntimeMeshLOD LOD, FDone Done);

private:
    struct FJob
    {
        TArray<FglTFRuntimeMeshLOD> LODs;
        FDone Done;
    };

    void BuildNext();

    UFUNCTION()
    void OnBuilt(USkeletalMesh* Mesh);

    UPROPERTY()
    TObjectPtr<UglTFRuntimeAsset> Asset;

    UPROPERTY()
    TObjectPtr<UObject> MeshOuter;

    TArray<FJob> Jobs;
    bool bBuilding = false;
};
