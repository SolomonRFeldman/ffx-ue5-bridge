#pragma once

#include "CoreMinimal.h"

// Bot: A texture's alpha on the CPU, at most FFXTextureAlphaReader's size.
struct FFFXTextureAlpha
{
    FIntPoint     Size = FIntPoint::ZeroValue;
    TArray<uint8> Texels;

    // Bot: The nearest texel, wrapping as FFX's character textures do.
    float At(const FVector2f& UV) const;
};

// Bot: Reads the alpha of textures FFX shares back from the GPU, never waiting on it: each is drawn into a small target
// of a plain format, whatever FFX compressed it as, and copied back over the next frames. Game thread.
class FFXTextureAlphaReader
{
public:
    // Bot: Null while it is on its way; the first call for a texture asks for it.
    const FFFXTextureAlpha* Find(uint32 Session, int32 TextureId);

    void Forget() { Reads.Reset(); }

private:
    struct FRead;

    TMap<TPair<uint32, int32>, TSharedPtr<FRead, ESPMode::ThreadSafe>> Reads;
};
