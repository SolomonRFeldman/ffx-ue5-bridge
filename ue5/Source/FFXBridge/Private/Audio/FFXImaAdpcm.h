#pragma once

#include "CoreMinimal.h"

// Bot: Decodes the IMA ADPCM of FMOD's sound banks: blocks of 64 frames, each a 4 byte state per channel, then 32 bytes of
// 4 bit steps per channel, the channels taking turns every 4 bytes.
class FFXImaAdpcm
{
public:
    static int64 EncodedLength(int32 Frames, int32 Channels);

    // Bot: Encoded holds EncodedLength bytes. One channel goes to both sides at equal power, as FMOD plays it in FFX.
    static TArray<int16> DecodeToStereo(TConstArrayView64<uint8> Encoded, int32 Frames, int32 Channels);
};
