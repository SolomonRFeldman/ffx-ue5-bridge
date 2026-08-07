#pragma once

#include "CoreMinimal.h"
#include "FFXMirrorTexture.h"

// Opens FFX's cross-process shared D3D12 texture by name and wraps it as a UFFXMirrorTexture.
// Must match FfxUe5.UiMirrorRenderTarget's Width/Height/SharedName exactly — hardcoded
// identically on both sides rather than transmitted, same convention as FFX_SHARED_MEMORY_NAME.
class FFXMirrorTextureImporter
{
public:
    UFFXMirrorTexture* TryAcquire(UObject* Outer) const;

private:
    static constexpr uint32 Width = 2560;
    static constexpr uint32 Height = 1440;
    static constexpr TCHAR SharedName[] = TEXT("FFX_UE5_UIMirror");
};
