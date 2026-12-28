#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "FFXSphereGridTypes.generated.h"

// Bot: Numbered as the mod's FfxSphereGrid.
UENUM(BlueprintType)
enum class EFFXSphereGrid : uint8
{
    Original,
    Standard,
    Expert
};

// What a node of the sphere grid is: empty, locked, or something it gives.
USTRUCT(BlueprintType)
struct FFFXSphereNodeKind
{
    GENERATED_BODY()

    // FFX's own number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Description;

    // How much each of Stats gains.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Amount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXStat> Stats;

    // It teaches Command.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bTeachesCommand = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXCommand Command;
};

// A node's number is its place in the grid's list.
USTRUCT(BlueprintType)
struct FFFXSphereNode
{
    GENERATED_BODY()

    // Spheres can change it as the game goes on.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXSphereNodeKind Kind;

    // On the grid, in FFX's own units, with y going down.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector2D Location = FVector2D::ZeroVector;

    // The characters who have activated it, by id.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<int32> ActivatedBy;
};

// A path between two nodes, both ways.
USTRUCT(BlueprintType)
struct FFFXSphereNodeLink
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 From = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 To = INDEX_NONE;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFFXSphereGridEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FFFXSphereNodeEvent, int32, NodeId, const FFFXSphereNode&, Node, const FFFXCharacter&, Character);
