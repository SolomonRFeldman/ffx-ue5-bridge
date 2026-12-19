using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Generic D3D11/DXGI vtable calls, invoked ad-hoc or hooked on pointers obtained at platform bind.
// Standard documented ABI slots - not FFX-specific, so they live in the mod, not fahrenheit-src.
internal static unsafe class FfxD3D11Calls
{
    [StructLayout(LayoutKind.Sequential)]
    private struct ComObject
    {
        public void** lpVtbl;
    }

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_D3D11CreateDeviceAndSwapChain(
        nint  pAdapter,
        int   DriverType,
        nint  Software,
        uint  Flags,
        nint  pFeatureLevels,
        uint  FeatureLevels,
        uint  SDKVersion,
        nint  pSwapChainDesc,
        nint* ppSwapChain,
        nint* ppDevice,
        nint  pFeatureLevel,
        nint* ppImmediateContext);
    public static FhCallHandle<d_D3D11_D3D11CreateDeviceAndSwapChain> D3D11_D3D11CreateDeviceAndSwapChain
        => new(new FhCallLocation("D3D11.dll", "D3D11CreateDeviceAndSwapChain"));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_DrawIndexed(
        ID3D11DeviceContext* pDeviceContext,
        uint                 IndexCount,
        uint                 StartIndexLocation,
        int                  BaseVertexLocation);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_DrawIndexed> D3D11_ID3D11DeviceContext_DrawIndexed
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[12]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_Draw(
        ID3D11DeviceContext* pDeviceContext,
        uint                 VertexCount,
        uint                 StartVertexLocation);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_Draw> D3D11_ID3D11DeviceContext_Draw
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[13]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_PSSetShader(
        ID3D11DeviceContext* pDeviceContext,
        void*                pPixelShader,
        nint                 ppClassInstances,
        uint                 NumClassInstances);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_PSSetShader> D3D11_ID3D11DeviceContext_PSSetShader
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[9]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateShader(
        ID3D11Device* pDevice,
        void*         pShaderBytecode,
        nuint         BytecodeLength,
        nint          pClassLinkage,
        void**        ppShader);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateShader> D3D11_ID3D11Device_CreateVertexShader
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[12]));
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateShader> D3D11_ID3D11Device_CreatePixelShader
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[15]));

    /// <summary>Bot: D3D11_MAPPED_SUBRESOURCE. Written by the driver, never by us, hence CS0649.</summary>
#pragma warning disable CS0649
    public struct FfxMappedSubresource
    {
        public void* pData;
        public uint  RowPitch;
        public uint  DepthPitch;
    }
#pragma warning restore CS0649

    [StructLayout(LayoutKind.Sequential)]
    public unsafe struct FfxSoDeclarationEntry
    {
        public uint  Stream;
        public byte* SemanticName;
        public uint  SemanticIndex;
        public byte  StartComponent;
        public byte  ComponentCount;
        public byte  OutputSlot;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct FfxBufferSrvDesc
    {
        public DXGI_FORMAT Format;
        public uint        ViewDimension; // D3D11_SRV_DIMENSION_BUFFEREX = 11
        public uint        FirstElement;
        public uint        NumElements;
        public uint        Flags;         // D3D11_BUFFEREX_SRV_FLAG_RAW = 1
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct FfxTexture2DUavDesc
    {
        public DXGI_FORMAT Format;
        public uint        ViewDimension; // D3D11_UAV_DIMENSION_TEXTURE2D = 4
        public uint        MipSlice;
        public uint        Unused0;
        public uint        Unused1;
    }

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate int d_ComQueryInterface(nint pUnknown, System.Guid* riid, void** ppvObject);
    public static FhCallHandle<d_ComQueryInterface> ComQueryInterface
        (nint ptr_unknown)
        => new(new FhCallLocation(((ComObject*)ptr_unknown)->lpVtbl[0]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate uint d_ComAddRef(nint pUnknown);
    public static FhCallHandle<d_ComAddRef> ComAddRef
        (nint ptr_unknown)
        => new(new FhCallLocation(((ComObject*)ptr_unknown)->lpVtbl[1]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate uint d_ComRelease(nint pUnknown);
    public static FhCallHandle<d_ComRelease> ComRelease
        (nint ptr_unknown)
        => new(new FhCallLocation(((ComObject*)ptr_unknown)->lpVtbl[2]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device5_CreateFence(
        nint         pDevice5,
        ulong        InitialValue,
        uint         Flags,
        System.Guid* riid,
        void**       ppFence);
    public static FhCallHandle<d_D3D11_ID3D11Device5_CreateFence> D3D11_ID3D11Device5_CreateFence
        (nint ptr_device5)
        => new(new FhCallLocation(((ComObject*)ptr_device5)->lpVtbl[68]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Fence_CreateSharedHandle(
        nint  pFence,
        void* pAttributes,
        uint  dwAccess,
        char* lpName,
        nint* pHandle);
    public static FhCallHandle<d_D3D11_ID3D11Fence_CreateSharedHandle> D3D11_ID3D11Fence_CreateSharedHandle
        (nint ptr_fence)
        => new(new FhCallLocation(((ComObject*)ptr_fence)->lpVtbl[7]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate ulong d_D3D11_ID3D11Fence_GetCompletedValue(nint pFence);
    public static FhCallHandle<d_D3D11_ID3D11Fence_GetCompletedValue> D3D11_ID3D11Fence_GetCompletedValue
        (nint ptr_fence)
        => new(new FhCallLocation(((ComObject*)ptr_fence)->lpVtbl[8]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11DeviceContext4_Signal(
        nint  pDeviceContext4,
        nint  pFence,
        ulong Value);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext4_Signal> D3D11_ID3D11DeviceContext4_Signal
        (nint ptr_device_context4)
        => new(new FhCallLocation(((ComObject*)ptr_device_context4)->lpVtbl[147]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11DeviceChild_GetPrivateData(
        nint         pDeviceChild,
        System.Guid* guid,
        uint*        pDataSize,
        void*        pData);
    public static FhCallHandle<d_D3D11_ID3D11DeviceChild_GetPrivateData> D3D11_ID3D11DeviceChild_GetPrivateData
        (nint ptr_device_child)
        => new(new FhCallLocation(((ComObject*)ptr_device_child)->lpVtbl[4]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11DeviceChild_SetPrivateData(
        nint         pDeviceChild,
        System.Guid* guid,
        uint         DataSize,
        void*        pData);
    public static FhCallHandle<d_D3D11_ID3D11DeviceChild_SetPrivateData> D3D11_ID3D11DeviceChild_SetPrivateData
        (nint ptr_device_child)
        => new(new FhCallLocation(((ComObject*)ptr_device_child)->lpVtbl[5]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateBuffer(
        ID3D11Device*           pDevice,
        D3D11_BUFFER_DESC*      pDesc,
        D3D11_SUBRESOURCE_DATA* pInitialData,
        ID3D11Buffer**          ppBuffer);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateBuffer> D3D11_ID3D11Device_CreateBuffer
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[3]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateTexture2D(
        ID3D11Device*         pDevice,
        D3D11_TEXTURE2D_DESC* pDesc,
        void*                 pInitialData,
        ID3D11Texture2D**     ppTexture2D);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateTexture2D> D3D11_ID3D11Device_CreateTexture2D
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[5]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateShaderResourceView(
        ID3D11Device*   pDevice,
        ID3D11Resource* pResource,
        void*           pDesc,
        nint*           ppSRView);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateShaderResourceView> D3D11_ID3D11Device_CreateShaderResourceView
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[7]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateUnorderedAccessView(
        ID3D11Device*   pDevice,
        ID3D11Resource* pResource,
        void*           pDesc,
        nint*           ppUAView);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateUnorderedAccessView> D3D11_ID3D11Device_CreateUnorderedAccessView
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[8]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateRenderTargetView(
        ID3D11Device*                  pDevice,
        ID3D11Resource*                pResource,
        D3D11_RENDER_TARGET_VIEW_DESC* pDesc,
        ID3D11RenderTargetView**       ppRTView);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateRenderTargetView> D3D11_ID3D11Device_CreateRenderTargetView
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[9]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateDepthStencilView(
        ID3D11Device*                  pDevice,
        ID3D11Resource*                pResource,
        void*                          pDesc,
        ID3D11DepthStencilView**       ppDepthStencilView);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateDepthStencilView> D3D11_ID3D11Device_CreateDepthStencilView
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[10]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateGeometryShaderWithStreamOutput(
        ID3D11Device*            pDevice,
        void*                    pShaderBytecode,
        nuint                    BytecodeLength,
        FfxSoDeclarationEntry*   pSODeclaration,
        uint                     NumEntries,
        uint*                    pBufferStrides,
        uint                     NumStrides,
        uint                     RasterizedStream,
        nint                     pClassLinkage,
        nint*                    ppGeometryShader);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateGeometryShaderWithStreamOutput> D3D11_ID3D11Device_CreateGeometryShaderWithStreamOutput
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[14]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateComputeShader(
        ID3D11Device* pDevice,
        void*         pShaderBytecode,
        nuint         BytecodeLength,
        nint          pClassLinkage,
        nint*         ppComputeShader);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateComputeShader> D3D11_ID3D11Device_CreateComputeShader
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[18]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateBlendState(
        ID3D11Device*      pDevice,
        D3D11_BLEND_DESC*  pBlendStateDesc,
        nint*              ppBlendState);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateBlendState> D3D11_ID3D11Device_CreateBlendState
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[20]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11Device_CreateDepthStencilState(
        ID3D11Device*             pDevice,
        D3D11_DEPTH_STENCIL_DESC* pDepthStencilDesc,
        nint*                     ppDepthStencilState);
    public static FhCallHandle<d_D3D11_ID3D11Device_CreateDepthStencilState> D3D11_ID3D11Device_CreateDepthStencilState
        (ID3D11Device* ptr_device)
        => new(new FhCallLocation(((ComObject*)ptr_device)->lpVtbl[21]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_GetDevice(
        ID3D11DeviceContext* pDeviceContext,
        ID3D11Device**       ppDevice);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_GetDevice> D3D11_ID3D11DeviceContext_GetDevice
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[3]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_PSSetShaderResources(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumViews,
        nint*                ppShaderResourceViews);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_PSSetShaderResources> D3D11_ID3D11DeviceContext_PSSetShaderResources
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[8]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_VSSetShader(
        ID3D11DeviceContext* pDeviceContext,
        nint                 pVertexShader,
        nint                 ppClassInstances,
        uint                 NumClassInstances);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_VSSetShader> D3D11_ID3D11DeviceContext_VSSetShader
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[11]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_D3D11_ID3D11DeviceContext_Map(
        ID3D11DeviceContext*  pDeviceContext,
        ID3D11Resource*       pResource,
        uint                  Subresource,
        uint                  MapType,
        uint                  MapFlags,
        FfxMappedSubresource* pMappedResource);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_Map> D3D11_ID3D11DeviceContext_Map
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[14]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_Unmap(
        ID3D11DeviceContext* pDeviceContext,
        ID3D11Resource*      pResource,
        uint                 Subresource);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_Unmap> D3D11_ID3D11DeviceContext_Unmap
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[15]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_PSSetConstantBuffers(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumBuffers,
        nint*                ppConstantBuffers);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_PSSetConstantBuffers> D3D11_ID3D11DeviceContext_PSSetConstantBuffers
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[16]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_IASetVertexBuffers(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumBuffers,
        nint*                ppVertexBuffers,
        uint*                pStrides,
        uint*                pOffsets);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_IASetVertexBuffers> D3D11_ID3D11DeviceContext_IASetVertexBuffers
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[18]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_GSSetShader(
        ID3D11DeviceContext* pDeviceContext,
        nint                 pShader,
        nint                 ppClassInstances,
        uint                 NumClassInstances);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_GSSetShader> D3D11_ID3D11DeviceContext_GSSetShader
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[23]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_IASetPrimitiveTopology(
        ID3D11DeviceContext* pDeviceContext,
        uint                 Topology);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_IASetPrimitiveTopology> D3D11_ID3D11DeviceContext_IASetPrimitiveTopology
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[24]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMSetRenderTargets(
        ID3D11DeviceContext*     pDeviceContext,
        uint                     NumViews,
        ID3D11RenderTargetView** ppRenderTargetViews,
        ID3D11DepthStencilView*  pDepthStencilView);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_OMSetRenderTargets> D3D11_ID3D11DeviceContext_OMSetRenderTargets
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[33]));

    // Bot: The other way render targets get bound. Unhooked, a single call through it would leave the
    // shadowed target stale for every draw after.
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews(
        ID3D11DeviceContext* pDeviceContext,
        uint                 NumRTVs,
        nint*                ppRenderTargetViews,
        nint                 pDepthStencilView,
        uint                 UAVStartSlot,
        uint                 NumUAVs,
        nint*                ppUnorderedAccessViews,
        uint*                pUAVInitialCounts);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews> D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[34]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMSetBlendState(
        ID3D11DeviceContext* pDeviceContext,
        nint                 pBlendState,
        float*               BlendFactor,
        uint                 SampleMask);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_OMSetBlendState> D3D11_ID3D11DeviceContext_OMSetBlendState
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[35]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMSetDepthStencilState(
        ID3D11DeviceContext* pDeviceContext,
        nint                 pDepthStencilState,
        uint                 StencilRef);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_OMSetDepthStencilState> D3D11_ID3D11DeviceContext_OMSetDepthStencilState
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[36]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_SOSetTargets(
        ID3D11DeviceContext* pDeviceContext,
        uint                 NumBuffers,
        nint*                ppSOTargets,
        uint*                pOffsets);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_SOSetTargets> D3D11_ID3D11DeviceContext_SOSetTargets
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[37]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_Dispatch(
        ID3D11DeviceContext* pDeviceContext,
        uint                 ThreadGroupCountX,
        uint                 ThreadGroupCountY,
        uint                 ThreadGroupCountZ);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_Dispatch> D3D11_ID3D11DeviceContext_Dispatch
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[41]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CopySubresourceRegion(
        ID3D11DeviceContext* pDeviceContext,
        ID3D11Resource*      pDstResource,
        uint                 DstSubresource,
        uint                 DstX,
        uint                 DstY,
        uint                 DstZ,
        ID3D11Resource*      pSrcResource,
        uint                 SrcSubresource,
        D3D11_BOX*           pSrcBox);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CopySubresourceRegion> D3D11_ID3D11DeviceContext_CopySubresourceRegion
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[46]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CopyResource(
        ID3D11DeviceContext* pDeviceContext,
        ID3D11Resource*      pDstResource,
        ID3D11Resource*      pSrcResource);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CopyResource> D3D11_ID3D11DeviceContext_CopyResource
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[47]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_UpdateSubresource(
        ID3D11DeviceContext* pDeviceContext,
        ID3D11Resource*      pDstResource,
        uint                 DstSubresource,
        void*                pDstBox,
        void*                pSrcData,
        uint                 SrcRowPitch,
        uint                 SrcDepthPitch);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_UpdateSubresource> D3D11_ID3D11DeviceContext_UpdateSubresource
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[48]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_ClearRenderTargetView(
        ID3D11DeviceContext*    pDeviceContext,
        ID3D11RenderTargetView* pRenderTargetView,
        float*                  ColorRGBA);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_ClearRenderTargetView> D3D11_ID3D11DeviceContext_ClearRenderTargetView
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[50]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_ClearDepthStencilView(
        ID3D11DeviceContext*    pDeviceContext,
        ID3D11DepthStencilView* pDepthStencilView,
        uint                    ClearFlags,
        float                   Depth,
        byte                    Stencil);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_ClearDepthStencilView> D3D11_ID3D11DeviceContext_ClearDepthStencilView
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[53]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSSetShaderResources(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumViews,
        nint*                ppShaderResourceViews);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSSetShaderResources> D3D11_ID3D11DeviceContext_CSSetShaderResources
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[67]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumUAVs,
        nint*                ppUnorderedAccessViews,
        uint*                pUAVInitialCounts);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews> D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[68]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSSetShader(
        ID3D11DeviceContext* pDeviceContext,
        nint                 pComputeShader,
        nint                 ppClassInstances,
        uint                 NumClassInstances);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSSetShader> D3D11_ID3D11DeviceContext_CSSetShader
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[69]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSSetConstantBuffers(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumBuffers,
        nint*                ppConstantBuffers);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSSetConstantBuffers> D3D11_ID3D11DeviceContext_CSSetConstantBuffers
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[71]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_VSGetConstantBuffers(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumBuffers,
        ID3D11Buffer**       ppConstantBuffers);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_VSGetConstantBuffers> D3D11_ID3D11DeviceContext_VSGetConstantBuffers
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[72]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_PSGetShaderResources(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumViews,
        nint*                ppShaderResourceViews);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_PSGetShaderResources> D3D11_ID3D11DeviceContext_PSGetShaderResources
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[73]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_IAGetInputLayout(
        ID3D11DeviceContext* pDeviceContext,
        nint*                ppInputLayout);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_IAGetInputLayout> D3D11_ID3D11DeviceContext_IAGetInputLayout
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[78]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_GSGetShader(
        ID3D11DeviceContext* pDeviceContext,
        nint*                ppGeometryShader,
        nint                 ppClassInstances,
        uint*                pNumClassInstances);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_GSGetShader> D3D11_ID3D11DeviceContext_GSGetShader
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[82]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMGetRenderTargets(
        ID3D11DeviceContext*     pDeviceContext,
        uint                     NumViews,
        ID3D11RenderTargetView** ppRenderTargetViews,
        ID3D11DepthStencilView** ppDepthStencilView);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_OMGetRenderTargets> D3D11_ID3D11DeviceContext_OMGetRenderTargets
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[89]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMGetBlendState(
        ID3D11DeviceContext* pDeviceContext,
        nint*                ppBlendState,
        float*               BlendFactor,
        uint*                pSampleMask);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_OMGetBlendState> D3D11_ID3D11DeviceContext_OMGetBlendState
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[91]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_OMGetDepthStencilState(
        ID3D11DeviceContext* pDeviceContext,
        nint*                ppDepthStencilState,
        uint*                pStencilRef);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_OMGetDepthStencilState> D3D11_ID3D11DeviceContext_OMGetDepthStencilState
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[92]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSGetShaderResources(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumViews,
        nint*                ppShaderResourceViews);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSGetShaderResources> D3D11_ID3D11DeviceContext_CSGetShaderResources
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[105]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSGetUnorderedAccessViews(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumUAVs,
        nint*                ppUnorderedAccessViews);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSGetUnorderedAccessViews> D3D11_ID3D11DeviceContext_CSGetUnorderedAccessViews
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[106]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSGetShader(
        ID3D11DeviceContext* pDeviceContext,
        nint*                ppComputeShader,
        nint                 ppClassInstances,
        uint*                pNumClassInstances);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSGetShader> D3D11_ID3D11DeviceContext_CSGetShader
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[107]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_CSGetConstantBuffers(
        ID3D11DeviceContext* pDeviceContext,
        uint                 StartSlot,
        uint                 NumBuffers,
        nint*                ppConstantBuffers);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_CSGetConstantBuffers> D3D11_ID3D11DeviceContext_CSGetConstantBuffers
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[109]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11View_GetResource(nint pView, nint* ppResource);
    public static FhCallHandle<d_D3D11_ID3D11View_GetResource> D3D11_ID3D11View_GetResource
        (nint ptr_view)
        => new(new FhCallLocation(((ComObject*)ptr_view)->lpVtbl[7]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11BlendState_GetDesc(nint pBlendState, D3D11_BLEND_DESC* pDesc);
    public static FhCallHandle<d_D3D11_ID3D11BlendState_GetDesc> D3D11_ID3D11BlendState_GetDesc
        (nint ptr_blend_state)
        => new(new FhCallLocation(((ComObject*)ptr_blend_state)->lpVtbl[7]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DepthStencilState_GetDesc(
        nint pDepthStencilState, D3D11_DEPTH_STENCIL_DESC* pDesc);
    public static FhCallHandle<d_D3D11_ID3D11DepthStencilState_GetDesc> D3D11_ID3D11DepthStencilState_GetDesc
        (nint ptr_depth_stencil_state)
        => new(new FhCallLocation(((ComObject*)ptr_depth_stencil_state)->lpVtbl[7]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11Buffer_GetDesc(
        ID3D11Buffer*      pBuffer,
        D3D11_BUFFER_DESC* pDesc);
    public static FhCallHandle<d_D3D11_ID3D11Buffer_GetDesc> D3D11_ID3D11Buffer_GetDesc
        (ID3D11Buffer* ptr_buffer)
        => new(new FhCallLocation(((ComObject*)ptr_buffer)->lpVtbl[10]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11Texture2D_GetDesc(nint pTexture, D3D11_TEXTURE2D_DESC* pDesc);
    public static FhCallHandle<d_D3D11_ID3D11Texture2D_GetDesc> D3D11_ID3D11Texture2D_GetDesc
        (nint ptr_texture)
        => new(new FhCallLocation(((ComObject*)ptr_texture)->lpVtbl[10]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_DXGI_IDXGIResource1_CreateSharedHandle(
        nint    pDXGIResource1,
        nint    pAttributes,
        uint    dwAccess,
        char*   lpName,
        nint*   pHandle);
    public static FhCallHandle<d_DXGI_IDXGIResource1_CreateSharedHandle> DXGI_IDXGIResource1_CreateSharedHandle
        (nint ptr_dxgi_resource1)
        => new(new FhCallLocation(((ComObject*)ptr_dxgi_resource1)->lpVtbl[13]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void d_D3D11_ID3D11DeviceContext_Flush(ID3D11DeviceContext* pDeviceContext);
    public static FhCallHandle<d_D3D11_ID3D11DeviceContext_Flush> D3D11_ID3D11DeviceContext_Flush
        (ID3D11DeviceContext* ptr_device_context)
        => new(new FhCallLocation(((ComObject*)ptr_device_context)->lpVtbl[111]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_DXGI_IDXGISwapChain_Present(nint pSwapChain, uint SyncInterval, uint Flags);
    public static FhCallHandle<d_DXGI_IDXGISwapChain_Present> DXGI_IDXGISwapChain_Present
        (nint ptr_swapchain)
        => new(new FhCallLocation(((ComObject*)ptr_swapchain)->lpVtbl[8]));

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate HRESULT d_DXGI_IDXGISwapChain_GetDesc(nint pSwapChain, void* pDesc);
    public static FhCallHandle<d_DXGI_IDXGISwapChain_GetDesc> DXGI_IDXGISwapChain_GetDesc
        (nint ptr_swapchain)
        => new(new FhCallLocation(((ComObject*)ptr_swapchain)->lpVtbl[12]));
}
