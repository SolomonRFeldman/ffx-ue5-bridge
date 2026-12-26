#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Shared memory replaced rather than resized, as the mod's GenerationalSection.cs writes it, for the mod's
// GenerationalSectionReader.cs.
class FFFXGenerationalSectionWriter
{
public:
    FFFXGenerationalSectionWriter(const FString& InName, uint32 LayoutVersion, uint32 InSession);

    // Bot: A zeroed section to fill, unseen by the mod until Publish, which frees the one before. Null when there is no
    // room for it, and the current one stays.
    FFXSharedMemoryChannel* Replace(int32 Size);
    void Publish();

    FFXSharedMemoryChannel& Current() { return Sections[CurrentIndex]; }

private:
    FString Name;
    uint32 Session;
    uint32 Generation = 0;
    FFXSharedMemoryChannel Anchor;
    FFXSharedMemoryChannel Sections[2];
    int32 CurrentIndex = 0;
};
