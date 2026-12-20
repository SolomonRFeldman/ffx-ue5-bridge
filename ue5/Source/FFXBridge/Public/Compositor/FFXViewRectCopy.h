#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"

// Bot: A copy of exactly a view's rect, so a texture coordinate over the screen addresses it directly.
namespace FFXViewRectCopy
{
    FFXBRIDGE_API FRDGTextureRef Copy(FRDGBuilder& GraphBuilder, const FScreenPassTexture& Source, const TCHAR* Name);
}
