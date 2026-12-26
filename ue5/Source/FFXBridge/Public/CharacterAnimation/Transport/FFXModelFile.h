#pragma once

#include "CoreMinimal.h"
#include "FFXModelFile.generated.h"

// Bot: A piece of the stores ffx.skeletons and ffx.realized-geometry: a model as the 'FXSK' file FFFXSkeletonFile reads.
USTRUCT()
struct FFFXModelFile
{
    GENERATED_BODY()

    UPROPERTY() TArray<uint8> Bytes;
};
