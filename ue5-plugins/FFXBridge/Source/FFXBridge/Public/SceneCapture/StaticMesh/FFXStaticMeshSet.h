#pragma once

#include "CoreMinimal.h"
#include "SceneCapture/FFXSceneGeometryAssembler.h"
#include "SceneCapture/FFXSceneGeometryStream.h"

class FFXSceneGroupTable;
class UFFXSceneMaterialBinder;
class USceneComponent;
class UStaticMeshComponent;

// Bot: One UStaticMesh per PMesh, accumulated from every static draw seen this scene and rebuilt
// when a new segment arrives. Owns the built components; the geometry component feeds draws in.
class FFXBRIDGE_API FFXStaticMeshSet
{
public:
    // Flushes everything when FFX releases the scene the meshes were built from.
    void OnSceneGeneration(int32 Generation);

    // Records a static draw; its mesh rebuilds in BuildPending if the draw is new.
    void Accumulate(const FFXSceneGeometryStream::FDrawRange& Draw, int64 GroupKey);

    bool IsTrackedGroup(int64 GroupKey) const { return GroupKeys.Contains(GroupKey); }
    const TSet<int64>& TrackedGroups() const { return GroupKeys; }

    // Binder null means no materials are applied; Eye feeds the one-time translucent sort.
    void BuildPending(const FFXSceneGeometryStream::FFrame& Frame,
                      FFXSceneGeometryAssembler& Assembler,
                      const FFXSceneGroupTable& Groups,
                      UFFXSceneMaterialBinder* Binder,
                      const FVector& Eye,
                      USceneComponent* Parent);

private:
    void Flush();

    void BuildOne(const FFXSceneGeometryStream::FFrame& Frame,
                  FFXSceneGeometryAssembler& Assembler,
                  const FFXSceneGroupTable& Groups,
                  UFFXSceneMaterialBinder* Binder,
                  const FVector& Eye,
                  USceneComponent* Parent,
                  int32 MeshId);

    // Bot: Every static draw seen for this scene, per PMesh and then per segment group - the
    // group is what becomes a material slot, so a PMesh keeps one slot per FFX segment.
    TMap<int32, TMap<int64, TArray<FFXSceneGeometryAssembler::FDrawSpan>>> DrawsByMeshId;

    TMap<int32, TWeakObjectPtr<UStaticMeshComponent>> MeshByMeshId;

    TSet<int32> PendingBuilds;

    // Bot: Groups a static mesh is drawn with; they own no section, so nothing else keeps their
    // material facts alive against the stale-cache sweep.
    TSet<int64> GroupKeys;

    // Bot: Which scene the built meshes belong to; a change means their PMeshes were released.
    int32 Generation = 0;

    // Bot: Names the built UStaticMesh; a rebuild cannot reuse the name of an object still being
    // torn down.
    int32 BuildSerial = 0;
};
