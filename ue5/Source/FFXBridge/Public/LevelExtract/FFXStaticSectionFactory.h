#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;

// Bot: Builds a real UStaticMesh from captured geometry. One mesh per PMesh, one slot per material
// group - the same shape the asset has in the game, so a later replacement can swap one asset
// at a time.
namespace FFXStaticSectionFactory
{
    struct FSlot
    {
        TArray<FVector>      Positions;
        TArray<FVector>      Normals;
        TArray<FVector2D>    Uvs;
        TArray<FLinearColor> Colours;
        TArray<int32>        Indices;

        UMaterialInterface* Material = nullptr;
    };

    // Bot: Returns null if nothing usable was supplied.
    FFXBRIDGE_API UStaticMeshComponent* Create(
        USceneComponent* Parent, TConstArrayView<FSlot> Slots, FName Name);
}
