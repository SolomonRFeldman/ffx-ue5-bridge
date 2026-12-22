#include "Realization/FFXRealizedMeshFactory.h"

#include "Engine/SkeletalMesh.h"
#include "glTFRuntimeAsset.h"
#include "glTFRuntimeFunctionLibrary.h"

namespace
{
    // Bot: glTFRuntime builds runtime meshes as a method of a parsed asset; an empty one is enough.
    const TCHAR* EmptyAsset = TEXT("{\"asset\":{\"version\":\"2.0\"}}");
}

bool UFFXRealizedMeshFactory::Start(UObject* Outer)
{
    MeshOuter = Outer;
    Asset = UglTFRuntimeFunctionLibrary::glTFLoadAssetFromString(EmptyAsset, FglTFRuntimeConfig());
    return Asset != nullptr;
}

void UFFXRealizedMeshFactory::Build(FglTFRuntimeMeshLOD LOD, FDone Done)
{
    FJob& Job = Jobs.AddDefaulted_GetRef();
    Job.LODs.Add(MoveTemp(LOD));
    Job.Done = MoveTemp(Done);
    if (!bBuilding) BuildNext();
}

void UFFXRealizedMeshFactory::BuildNext()
{
    if (Jobs.IsEmpty()) return;
    bBuilding = true;

    FglTFRuntimeSkeletalMeshConfig Config;
    Config.Outer = MeshOuter;

    FglTFRuntimeSkeletalMeshAsync Built;
    Built.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UFFXRealizedMeshFactory, OnBuilt));
    Asset->LoadSkeletalMeshFromRuntimeLODsAsync(Jobs[0].LODs, INDEX_NONE, Built, Config);
}

void UFFXRealizedMeshFactory::OnBuilt(USkeletalMesh* Mesh)
{
    FJob Job = MoveTemp(Jobs[0]);
    Jobs.RemoveAt(0);
    bBuilding = false;

    Job.Done(Mesh);
    BuildNext();
}
