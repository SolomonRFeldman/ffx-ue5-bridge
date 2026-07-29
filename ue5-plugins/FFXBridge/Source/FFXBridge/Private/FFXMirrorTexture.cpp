#include "FFXMirrorTexture.h"
#include "TextureResource.h"
#include "RenderingThread.h"
#include "RHICommandList.h"

// Bot: Wraps a texture imported from FFX, allocating none of its own. Materials and Canvas sample a UTexture through
// its texture reference, so InitRHI points that at the texture too.
class FFXMirrorTextureResource final : public FTextureResource
{
public:
    FFXMirrorTextureResource(FTextureRHIRef InExternalTextureRHI, uint32 InSizeX, uint32 InSizeY)
        : ExternalTextureRHI(MoveTemp(InExternalTextureRHI))
        , SizeX(InSizeX)
        , SizeY(InSizeY)
    {
    }

    virtual void InitRHI(FRHICommandListBase& RHICmdList) override
    {
        TextureRHI = ExternalTextureRHI;
        TextureRHI->SetName(TEXT("FFXMirrorTexture"));

        FSamplerStateInitializerRHI SamplerStateInitializer(SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp);
        SamplerStateRHI = GetOrCreateSamplerState(SamplerStateInitializer);

        RHICmdList.UpdateTextureReference(GetTextureReference(), TextureRHI);
    }

    virtual void ReleaseRHI() override
    {
        RHIClearTextureReference(GetTextureReference());
        TextureRHI.SafeRelease();
        FTextureResource::ReleaseRHI();
    }

    virtual uint32 GetSizeX() const override { return SizeX; }
    virtual uint32 GetSizeY() const override { return SizeY; }
    virtual FString GetFriendlyName() const override { return TEXT("FFXMirrorTexture"); }

private:
    FTextureRHIRef ExternalTextureRHI;
    uint32 SizeX;
    uint32 SizeY;
};

void UFFXMirrorTexture::SetExternalTextureRHI(FTextureRHIRef InTextureRHI, uint32 InSizeX, uint32 InSizeY)
{
    ExternalTextureRHI = MoveTemp(InTextureRHI);
    SizeX = InSizeX;
    SizeY = InSizeY;
    UpdateResource();
}

FTextureResource* UFFXMirrorTexture::CreateResource()
{
    if (!ExternalTextureRHI.IsValid())
    {
        return nullptr;
    }
    return new FFXMirrorTextureResource(ExternalTextureRHI, SizeX, SizeY);
}
