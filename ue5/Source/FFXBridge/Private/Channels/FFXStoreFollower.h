#pragma once

#include "CoreMinimal.h"

class UFFXChannelSubsystem;

// Bot: Tells which pieces of one of FFX's stores changed.
class FFFXStoreFollower
{
public:
    explicit FFFXStoreFollower(const TCHAR* InName) : Name(InName) {}

    struct FChanges
    {
        // Bot: New or replaced.
        TArray<FString> Arrived;
        // Bot: Gone or replaced; all of them once FFX stops or restarts.
        TArray<FString> Left;
    };

    // Bot: What changed since the last call.
    FChanges Follow(UFFXChannelSubsystem& Channels);

private:
    FString Name;
    TMap<FString, int32> Versions;
};
