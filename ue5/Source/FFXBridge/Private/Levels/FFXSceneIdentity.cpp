#include "Levels/FFXSceneIdentity.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSceneIdentity)

bool FFFXSceneIdentity::ParseAreaAndFolder(const FString& LevelName, FString& OutArea, FString& OutFolder)
{
    TArray<FString> Parts;
    LevelName.ParseIntoArray(Parts, TEXT("/"));
    if (Parts.Num() < 3)
        return false;

    OutArea = Parts[1];
    OutFolder = Parts[2];
    return true;
}
