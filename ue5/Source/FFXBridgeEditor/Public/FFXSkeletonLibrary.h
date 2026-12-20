#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FFXSkeletonLibrary.generated.h"

class USkeleton;

// Bot: Adds bones to a skeleton asset, which Unreal otherwise only does from a mesh that has them.
UCLASS()
class UFFXSkeletonLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Bot: Transform is relative to Parent. False if Parent isn't there or Bone already is.
    UFUNCTION(BlueprintCallable, Category = "FFX|Content")
    static bool AddBone(USkeleton* Skeleton, FName Bone, FName Parent, const FTransform& Transform);
};
