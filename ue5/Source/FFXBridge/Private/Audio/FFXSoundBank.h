#pragma once

#include "CoreMinimal.h"

class FFXDataArchive;
class USoundWavePCMBuffer;

// Bot: One of FFX's banks of sound effects, an FMOD FSB5 file whose sounds are named by FFX's own numbers. Only its list and
// the sounds asked for are read, into memory: FFX's sounds are never saved or shipped.
class FFXSoundBank
{
public:
    // Bot: Unset, with the reason logged, when the archive can't give a bank this can read.
    static TOptional<FFXSoundBank> Open(const FFXDataArchive& Archive, const FString& Path);

    // Bot: Null, with the reason logged, when the bank has no such sound or can't give it. Always in stereo.
    USoundWavePCMBuffer* Read(const FString& Name) const;

private:
    struct FSound
    {
        int64 Start = 0;
        int32 Frames = 0;
        int32 Channels = 0;
        int32 SampleRate = 0;
    };

    FFXSoundBank(const FFXDataArchive& InArchive, const FString& InPath) : Archive(InArchive), Path(InPath) {}

    bool ReadList();

    const FFXDataArchive& Archive;
    FString Path;
    TMap<FString, FSound> Sounds;
};
