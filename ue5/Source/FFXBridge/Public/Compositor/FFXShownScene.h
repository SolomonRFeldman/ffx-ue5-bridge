#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

#include <atomic>

class FRHICommandListBase;
class UTexture;

// Bot: The textures FFX's scene is mirrored into: its opaque draws, its transparent ones, its refraction water
// and the depth all of them left, which FFX's effects are tested against.
enum class EFFXSceneTexture : uint8
{
    Colour,
    Depth,
    TransparentColour,
    TransparentDepth,
    WaterOverBlack,
    WaterOverWhite,
    DrawnDepth,
    Count
};

// Bot: One FFX frame's mirrored scene; a null texture is one the frame didn't draw.
struct FFXMirroredScene
{
    FRHITexture* Textures[static_cast<int32>(EFFXSceneTexture::Count)] = {};

    FRHITexture*& operator[](EFFXSceneTexture Kind) { return Textures[static_cast<int32>(Kind)]; }

    bool HasOpaque() const { return HasAll(EFFXSceneTexture::Colour, EFFXSceneTexture::Depth); }
    bool HasTransparent() const { return HasAll(EFFXSceneTexture::Colour, EFFXSceneTexture::DrawnDepth); }

private:
    bool HasAll(EFFXSceneTexture First, EFFXSceneTexture Last) const
    {
        for (int32 Index = static_cast<int32>(First); Index <= static_cast<int32>(Last); ++Index)
        {
            if (!Textures[Index]) return false;
        }
        return true;
    }
};

// Bot: The mirrored scene UE5 shows, behind textures whose materials never change: the render thread points them at each
// FFX frame's own as it arrives, just before UE5 draws with them.
class FFXBRIDGE_API FFXShownScene
{
public:
    // Bot: Game thread: the textures Show points, in EFFXSceneTexture's order.
    void Follow(TConstArrayView<UTexture*> Textures);

    // Bot: Render thread, before UE5 works out what is visible.
    void Show_RenderThread(FRHICommandListBase& RHICmdList, const FFXMirroredScene& Scene);

    // Bot: Any thread, while the frame renders.
    bool ShowsOpaque() const { return bShowsOpaque; }
    bool ShowsTransparent() const { return bShowsTransparent; }

private:
    static constexpr int32 Count = static_cast<int32>(EFFXSceneTexture::Count);

    FTextureReferenceRHIRef References[Count];
    FTextureRHIRef Pointed[Count];
    std::atomic<bool> bShowsOpaque = false;
    std::atomic<bool> bShowsTransparent = false;
};
