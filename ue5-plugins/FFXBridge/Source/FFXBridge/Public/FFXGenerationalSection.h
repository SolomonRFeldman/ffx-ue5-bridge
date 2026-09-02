#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Follows shared memory the mod's GenerationalSection.cs replaces rather than resizes. The anchor names the
// current section; the one before it stays mapped for readers finishing with it. Game thread only.
class FFXBRIDGE_API FFXGenerationalSection
{
public:
    FFXGenerationalSection(const TCHAR* InName, uint32 InLayoutVersion);

    // Bot: False until the mod has created the anchor, or when its layout differs. Refresh maps a section.
    bool Open();

    enum class EChange { None, NewGeneration, NewSession };

    // Bot: Maps the generation the anchor names, if it is new. NewSession means the game restarted, and nothing
    // of the last run stays mapped.
    EChange Refresh();

    const FFXSharedMemoryChannel& Current() const { return Sections[CurrentIndex]; }
    const FFXSharedMemoryChannel& Previous() const { return Sections[1 - CurrentIndex]; }
    uint32 GetSession() const { return Session; }

private:
    bool IsLayoutCurrent() const;

    const TCHAR* Name;
    uint32 LayoutVersion;

    FFXSharedMemoryChannel Anchor;
    FFXSharedMemoryChannel Sections[2];
    int32 CurrentIndex = 0;
    uint32 Session = 0;
    uint32 Generation = 0;
    uint32 RejectedSession = 0;
};
