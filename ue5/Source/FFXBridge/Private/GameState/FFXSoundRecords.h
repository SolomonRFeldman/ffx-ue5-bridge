#pragma once

#include "CoreMinimal.h"
#include "FFXSoundRecords.generated.h"

// Bot: The channel ffx.sound.music, from the mod's SoundRecord.cs.
USTRUCT()
struct FFFXMusicRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Track = INDEX_NONE;
};

// Bot: The channel ffx.sound.effects. Volume and Pan are FFX's own 0-127.
USTRUCT()
struct FFFXSoundEffectStarted
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() int32 Volume = 0;
    UPROPERTY() int32 Pan = 0;
};
