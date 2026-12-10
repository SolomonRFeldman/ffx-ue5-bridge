#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

// Bot: A talking mouth with no lip sync: opens and shuts the jaw at random, at about the rate of speech.
class FFFXBabbleFlap
{
public:
    FFFXBabbleFlap();

    // Bot: How far open the jaw is after DeltaSeconds more, 0 to 1. It eases shut once the talking stops.
    float Advance(float DeltaSeconds, bool bTalking);

private:
    void NextBeat();

    FRandomStream Random;
    float Open = 0.0f;
    float OpenRate = 0.0f;
    float Target = 0.0f;
    float SecondsLeft = 0.0f;
    bool  bOpening = false;
};
