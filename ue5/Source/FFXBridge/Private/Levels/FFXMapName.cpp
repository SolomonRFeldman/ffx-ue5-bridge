#include "Levels/FFXMapName.h"

bool FFXMapName::ParseAreaAndFolder(const FString& LevelName, FString& OutArea, FString& OutFolder)
{
    TArray<FString> Parts;
    LevelName.ParseIntoArray(Parts, TEXT("/"));
    if (Parts.Num() < 3)
        return false;

    OutArea = Parts[1];
    OutFolder = Parts[2];
    return true;
}
