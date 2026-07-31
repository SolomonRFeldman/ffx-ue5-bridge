using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using FhComVtblAccessor = Fahrenheit.FhCall.FhComVtblAccessor;

namespace FfxUe5;

// Generic D3D11/DXGI vtable calls the UI mirror needs, called ad-hoc (not hooked) using a device
// or device-context pointer already obtained from a DrawIndexed event's DeviceContext. Standard,
// publicly documented D3D11/DXGI ABI vtable slots — not FFX-specific, so they live in the mod
// rather than fahrenheit-src, unlike the DrawIndexed/PSSetShader/CreatePixelShader hooks
// themselves (those need FhCall's restricted, runtime-only IFhPlatformUser.platform_bind to
// obtain a device pointer at the earliest possible hook point, which a mod's assembly can't
// implement).
internal static unsafe class FfxD3D11Calls
{
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMSetRenderTargets(
        ID3D11DeviceContext*     pDeviceContext,
        uint                     NumViews,
        ID3D11RenderTargetView** ppRenderTargetViews,
        ID3D11DepthStencilView*  pDepthStencilView);
    public static FhMethodHandle<d_D3D11_ID3D11DeviceContext_OMSetRenderTargets> D3D11_ID3D11DeviceContext_OMSetRenderTargets
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device_context)->lpVtbl[33]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMGetRenderTargets(
        ID3D11DeviceContext*     pDeviceContext,
        uint                     NumViews,
        ID3D11RenderTargetView** ppRenderTargetViews,
        ID3D11DepthStencilView** ppDepthStencilView);
    public static FhMethodHandle<d_D3D11_ID3D11DeviceContext_OMGetRenderTargets> D3D11_ID3D11DeviceContext_OMGetRenderTargets
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device_context)->lpVtbl[89]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_ClearRenderTargetView(
        ID3D11DeviceContext*    pDeviceContext,
        ID3D11RenderTargetView* pRenderTargetView,
        float*                  ColorRGBA);
    public static FhMethodHandle<d_D3D11_ID3D11DeviceContext_ClearRenderTargetView> D3D11_ID3D11DeviceContext_ClearRenderTargetView
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device_context)->lpVtbl[50]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateTexture2D(
        ID3D11Device*         pDevice,
        D3D11_TEXTURE2D_DESC* pDesc,
        void*                 pInitialData,
        ID3D11Texture2D**     ppTexture2D);
    public static FhMethodHandle<d_D3D11_ID3D11Device_CreateTexture2D> D3D11_ID3D11Device_CreateTexture2D
        (ID3D11Device* ptr_device)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device)->lpVtbl[5]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateRenderTargetView(
        ID3D11Device*                  pDevice,
        ID3D11Resource*                pResource,
        D3D11_RENDER_TARGET_VIEW_DESC* pDesc,
        ID3D11RenderTargetView**       ppRTView);
    public static FhMethodHandle<d_D3D11_ID3D11Device_CreateRenderTargetView> D3D11_ID3D11Device_CreateRenderTargetView
        (ID3D11Device* ptr_device)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device)->lpVtbl[9]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_GetDevice(
        ID3D11DeviceContext* pDeviceContext,
        ID3D11Device**       ppDevice);
    public static FhMethodHandle<d_D3D11_ID3D11DeviceContext_GetDevice> D3D11_ID3D11DeviceContext_GetDevice
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device_context)->lpVtbl[3]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11BlendState_GetDesc(nint pBlendState, D3D11_BLEND_DESC* pDesc);
    public static FhMethodHandle<d_D3D11_ID3D11BlendState_GetDesc> D3D11_ID3D11BlendState_GetDesc
        (nint ptr_blend_state)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_blend_state)->lpVtbl[7]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateBlendState(
        ID3D11Device*      pDevice,
        D3D11_BLEND_DESC*  pBlendStateDesc,
        nint*              ppBlendState);
    public static FhMethodHandle<d_D3D11_ID3D11Device_CreateBlendState> D3D11_ID3D11Device_CreateBlendState
        (ID3D11Device* ptr_device)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device)->lpVtbl[20]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMSetBlendState(
        ID3D11DeviceContext* pDeviceContext,
        nint                 pBlendState,
        float*               BlendFactor,
        uint                 SampleMask);
    public static FhMethodHandle<d_D3D11_ID3D11DeviceContext_OMSetBlendState> D3D11_ID3D11DeviceContext_OMSetBlendState
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device_context)->lpVtbl[35]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMGetBlendState(
        ID3D11DeviceContext* pDeviceContext,
        nint*                ppBlendState,
        float*               BlendFactor,
        uint*                pSampleMask);
    public static FhMethodHandle<d_D3D11_ID3D11DeviceContext_OMGetBlendState> D3D11_ID3D11DeviceContext_OMGetBlendState
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_device_context)->lpVtbl[91]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate uint d_ComRelease(nint pUnknown);
    public static FhMethodHandle<d_ComRelease> ComRelease
        (nint ptr_unknown)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_unknown)->lpVtbl[2]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate int d_ComQueryInterface(nint pUnknown, System.Guid* riid, void** ppvObject);
    public static FhMethodHandle<d_ComQueryInterface> ComQueryInterface
        (nint ptr_unknown)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_unknown)->lpVtbl[0]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_DXGI_IDXGIResource1_CreateSharedHandle(
        nint    pDXGIResource1,
        nint    pAttributes,
        uint    dwAccess,
        char*   lpName,
        nint*   pHandle);
    public static FhMethodHandle<d_DXGI_IDXGIResource1_CreateSharedHandle> DXGI_IDXGIResource1_CreateSharedHandle
        (nint ptr_dxgi_resource1)
        => new(new FhMethodLocation(((FhComVtblAccessor*)ptr_dxgi_resource1)->lpVtbl[13]));
}
