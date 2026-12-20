#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

// Bot: The blink of a face with nothing else moving its eyes, every few seconds at random.
class FFFXRandomBlink
{
public:
    FFFXRandomBlink();

    // Bot: How shut the eyes are after DeltaSeconds more, 0 to 1.
    float Advance(float DeltaSeconds);

private:
    void WaitForNext();

    FRandomStream Random;
    // Bot: Since the blink began; negative until then.
    float Seconds = 0.0f;
};
