#pragma once

#include "CoreMinimal.h"

// Bot: A connected monitor the game window can be on. Id and Index are what UE5's game user settings save it by.
struct FFXMonitor
{
    FString Id;
    FString Name;
    int32 Index = INDEX_NONE;
    FIntPoint TopLeft = FIntPoint::ZeroValue;

    // Bot: In the order they stand on the desktop, left to right.
    static TArray<FFXMonitor> LeftToRight();
    static TOptional<FFXMonitor> Find(const FString& Id);
    static TOptional<FFXMonitor> OfGameWindow();
};
