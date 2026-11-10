#include "UiCapture/FFXMirrorTextureImporter.h"

#if PLATFORM_WINDOWS
#include "ID3D12DynamicRHI.h"
#endif

UFFXMirrorTexture* FFXMirrorTextureImporter::TryAcquire(UObject* Outer) const
{
#if PLATFORM_WINDOWS
    if (!IsRHID3D12())
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: current RHI is not D3D12 — mirror import is D3D12-only, skipping"));
        return nullptr;
    }

    ID3D12DynamicRHI* D3D12RHI = GetID3D12DynamicRHI();
    ID3D12Device* Device = D3D12RHI->RHIGetDevice(0);
    if (!Device)
    {
        return nullptr;
    }

    HANDLE LocalHandle = nullptr;
    HRESULT Hr = Device->OpenSharedHandleByName(*SharedName, GENERIC_ALL, &LocalHandle);
    if (FAILED(Hr) || !LocalHandle)
    {
        return nullptr;
    }

    TRefCountPtr<ID3D12Resource> D3D12Res;
    Hr = Device->OpenSharedHandle(LocalHandle, IID_PPV_ARGS(D3D12Res.GetInitReference()));
    CloseHandle(LocalHandle);
    if (FAILED(Hr) || !D3D12Res.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: OpenSharedHandle(\"%s\") failed: 0x%08X"), *SharedName, Hr);
        return nullptr;
    }

    // TexCreate_SRGB: the shared texture is plain B8G8R8A8_UNORM (not _UNORM_SRGB); without this
    // flag UE5's linear-workflow pipeline treats the sampled bytes as already-linear and washes
    // the image out.
    FTextureRHIRef WrappedRHI = D3D12RHI->RHICreateTexture2DFromResource(
        PF_B8G8R8A8, TexCreate_ShaderResource | TexCreate_SRGB, FClearValueBinding::None, D3D12Res.GetReference());

    if (!WrappedRHI.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: RHICreateTexture2DFromResource failed for \"%s\""), *SharedName);
        return nullptr;
    }

    UFFXMirrorTexture* Texture = NewObject<UFFXMirrorTexture>(Outer, NAME_None, RF_Transient);
    Texture->SetExternalTextureRHI(WrappedRHI, Width, Height);

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: mirror texture \"%s\" acquired (%dx%d)"), *SharedName, Width, Height);
    return Texture;
#else
    UE_LOG(LogTemp, Warning, TEXT("FFXBridge: mirror import is Windows/D3D12-only"));
    return nullptr;
#endif
}
