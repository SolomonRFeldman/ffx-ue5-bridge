#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2DDynamic.h"
#include "FFXMirrorTexture.generated.h"

// Wraps an externally-created RHI texture (imported from FFX's cross-process shared D3D11
// texture — see AFFXBridgeHud's acquisition logic) as something Canvas/materials can sample,
// with zero CPU copy. Subclasses UTexture2DDynamic purely to reuse its existing SizeX/SizeY/
// UpdateResource plumbing — CreateResource() is the only thing actually overridden; the base
// class's own FTexture2DDynamicResource (which allocates its own texture) is never used.
UCLASS()
class FFXBRIDGE_API UFFXMirrorTexture : public UTexture2DDynamic
{
    GENERATED_BODY()

public:
    // Called once, after the shared handle has been opened and wrapped into an FTextureRHIRef.
    // Safe to call again if the handle needs re-acquiring (e.g. after FFX relaunches).
    void SetExternalTextureRHI(FTextureRHIRef InTextureRHI, uint32 InSizeX, uint32 InSizeY);

    virtual FTextureResource* CreateResource() override;

private:
    FTextureRHIRef ExternalTextureRHI;
};
