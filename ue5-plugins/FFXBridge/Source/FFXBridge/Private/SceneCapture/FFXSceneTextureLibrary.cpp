#include "SceneCapture/FFXSceneTextureLibrary.h"

#include "FFXMirrorTexture.h"
#include "RHI.h"

#if PLATFORM_WINDOWS
#include "ID3D12DynamicRHI.h"
#include "d3d12.h"
#endif

namespace
{
#if PLATFORM_WINDOWS
    EPixelFormat ToPixelFormat(DXGI_FORMAT Format)
    {
        switch (Format)
        {
        case DXGI_FORMAT_BC1_UNORM:
        case DXGI_FORMAT_BC1_UNORM_SRGB:
        case DXGI_FORMAT_BC1_TYPELESS:
            return PF_DXT1;

        case DXGI_FORMAT_BC2_UNORM:
        case DXGI_FORMAT_BC2_UNORM_SRGB:
            return PF_DXT3;

        case DXGI_FORMAT_BC3_UNORM:
        case DXGI_FORMAT_BC3_UNORM_SRGB:
        case DXGI_FORMAT_BC3_TYPELESS:
            return PF_DXT5;

        case DXGI_FORMAT_BC4_UNORM:  return PF_BC4;
        case DXGI_FORMAT_BC5_UNORM:  return PF_BC5;
        case DXGI_FORMAT_BC7_UNORM:
        case DXGI_FORMAT_BC7_UNORM_SRGB:
            return PF_BC7;

        case DXGI_FORMAT_B8G8R8A8_UNORM:
        case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
            return PF_B8G8R8A8;

        case DXGI_FORMAT_R8G8B8A8_UNORM:
        case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
            return PF_R8G8B8A8;

        case DXGI_FORMAT_R32_FLOAT:
            return PF_R32_FLOAT;

        default:
            return PF_Unknown;
        }
    }

    // FFX renders in gamma space, so its albedo needs an sRGB view or UE5's linear pipeline reads
    // it ~2.4x too bright. BC4/BC5 excluded: data channels, no sRGB variant.
    bool IsGammaEncodedColor(EPixelFormat PixelFormat)
    {
        switch (PixelFormat)
        {
        case PF_DXT1:
        case PF_DXT3:
        case PF_DXT5:
        case PF_BC7:
        case PF_B8G8R8A8:
        case PF_R8G8B8A8:
            return true;

        default:
            return false;
        }
    }
#endif
}

namespace
{

FTextureRHIRef OpenSharedTextureRHI(
    const FString& SharedName, FFXSceneTextureLibrary::EColourSpace ColourSpace,
    uint32& OutSizeX, uint32& OutSizeY)
{
    OutSizeX = 0;
    OutSizeY = 0;

#if PLATFORM_WINDOWS
    if (!IsRHID3D12())
    {
        return FTextureRHIRef();
    }

    ID3D12DynamicRHI* DynamicRHI = GetID3D12DynamicRHI();
    ID3D12Device* Device = DynamicRHI->RHIGetDevice(0);
    if (!Device)
    {
        return FTextureRHIRef();
    }

    HANDLE NamedHandle = nullptr;
    HRESULT Hr = Device->OpenSharedHandleByName(*SharedName, GENERIC_ALL, &NamedHandle);
    if (FAILED(Hr) || !NamedHandle)
    {
        static int32 ReportedFailures = 0;
        if (ReportedFailures++ % 64 == 0)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("FFXBridge: [scene-tex] '%s' not available yet (0x%08X), attempt %d"),
                *SharedName, Hr, ReportedFailures);
        }
        return FTextureRHIRef();
    }

    TRefCountPtr<ID3D12Resource> SharedResource;
    Hr = Device->OpenSharedHandle(NamedHandle, IID_PPV_ARGS(SharedResource.GetInitReference()));
    CloseHandle(NamedHandle);
    if (FAILED(Hr) || !SharedResource.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [scene-tex] OpenSharedHandle('%s') failed: 0x%08X"), *SharedName, Hr);
        return FTextureRHIRef();
    }

    const D3D12_RESOURCE_DESC Desc = SharedResource->GetDesc();
    const EPixelFormat PixelFormat = ToPixelFormat(Desc.Format);
    if (PixelFormat == PF_Unknown)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("FFXBridge: [scene-tex] '%s' has unmapped DXGI format %d"), *SharedName, static_cast<int32>(Desc.Format));
        return FTextureRHIRef();
    }

    const bool bDecodeToLinear = ColourSpace == FFXSceneTextureLibrary::EColourSpace::Linear
                              && IsGammaEncodedColor(PixelFormat);

    const ETextureCreateFlags ColorSpaceFlag = bDecodeToLinear ? TexCreate_SRGB : TexCreate_None;

    FTextureRHIRef WrappedRHI = DynamicRHI->RHICreateTexture2DFromResource(
        PixelFormat, TexCreate_ShaderResource | ColorSpaceFlag, FClearValueBinding::None, SharedResource.GetReference());

    if (!WrappedRHI.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [scene-tex] Wrapping '%s' failed"), *SharedName);
        return FTextureRHIRef();
    }

    OutSizeX = static_cast<uint32>(Desc.Width);
    OutSizeY = static_cast<uint32>(Desc.Height);

    return WrappedRHI;
#else
    return FTextureRHIRef();
#endif
}

}

UFFXMirrorTexture* FFXSceneTextureLibrary::OpenSharedTexture(
    uint32 Session, int32 TextureId, UObject* Outer, EColourSpace ColourSpace)
{
    if (TextureId < 0)
    {
        return nullptr;
    }
    return OpenSharedTextureByName(
        FString::Printf(TEXT("FFX_GPU_Texture_%u_%d"), Session, TextureId), Outer, ColourSpace);
}

UFFXMirrorTexture* FFXSceneTextureLibrary::OpenSharedTextureByName(
    const FString& SharedName, UObject* Outer, EColourSpace ColourSpace)
{
    uint32 SizeX = 0;
    uint32 SizeY = 0;
    FTextureRHIRef WrappedRHI = OpenSharedTextureRHI(SharedName, ColourSpace, SizeX, SizeY);
    if (!WrappedRHI.IsValid())
    {
        return nullptr;
    }

    UFFXMirrorTexture* Texture = NewObject<UFFXMirrorTexture>(Outer);
    Texture->SetWrapAddressing(true);
    Texture->SetExternalTextureRHI(WrappedRHI, SizeX, SizeY);

    return Texture;
}
