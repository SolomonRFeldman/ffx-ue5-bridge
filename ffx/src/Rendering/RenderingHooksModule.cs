using System;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Takes the game's device, context and swap chain from D3D11CreateDeviceAndSwapChain and raises RenderingEvents
// from hooks on their vtables. Fahrenheit loads last, so its creation hook wraps this one and it binds after this does. A
// late hook runs inside the ones before it, so Present waits for Fahrenheit's: PresentCalled then follows ImGui's draws.
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class RenderingHooksModule : FhModule
{
    private nint _device;
    private nint _deviceContext;
    private nint _swapChain;
    private nint _boundPixelShader;
    private bool _presentBound;

    private readonly CachedCall<FfxD3D11Calls.d_D3D11_D3D11CreateDeviceAndSwapChain> _createDeviceAndSwapChain
        = new(() => FfxD3D11Calls.D3D11_D3D11CreateDeviceAndSwapChain);

    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_DrawIndexed>? _drawIndexed;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_Draw>?        _draw;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_PSSetShader>? _psSetShader;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11Device_CreateShader>?       _createPixelShader;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11Device_CreateShader>?       _createVertexShader;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11Device_CreateTexture2D>?    _createTexture2d;
    private CachedCall<FfxD3D11Calls.d_DXGI_IDXGISwapChain_Present>?           _present;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        bool hooked = _createDeviceAndSwapChain.Hook(this, h_create_device_and_swap_chain);
        if (!hooked) _logger.Error("[rendering] D3D11CreateDeviceAndSwapChain hook failed");
        return hooked;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private HRESULT h_create_device_and_swap_chain(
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
        nint* ppImmediateContext)
    {
        HRESULT hr = _createDeviceAndSwapChain.Next(
            pAdapter, DriverType, Software, Flags, pFeatureLevels, FeatureLevels, SDKVersion,
            pSwapChainDesc, ppSwapChain, ppDevice, pFeatureLevel, ppImmediateContext);

        if (hr != HRESULT.S_OK || ppSwapChain == null || ppDevice == null || ppImmediateContext == null) return hr;

        Bind((ID3D11Device*)*ppDevice, (ID3D11DeviceContext*)*ppImmediateContext, *ppSwapChain);
        return hr;
    }

    // Bot: Fahrenheit calls this from its own Present hook, before it calls on into the rest of the chain.
    public override void render_imgui()
    {
        if (_presentBound) return;
        _presentBound = true;

        nint swapChain = _swapChain;
        _present = new(() => FfxD3D11Calls.DXGI_IDXGISwapChain_Present(swapChain));
        if (!_present.Hook(this, h_present)) _logger.Error("[rendering] Present hook failed; PresentCalled will be missing");

        RenderingEvents.PresentBound.Raise(Platform());
    }

    // Bot: Every hook goes in before PlatformBound is raised, so hooks its subscribers install run inside these ones.
    private void Bind(ID3D11Device* device, ID3D11DeviceContext* deviceContext, nint swapChain)
    {
        nint context = (nint)deviceContext, boundDevice = (nint)device;
        _device        = boundDevice;
        _deviceContext = context;
        _swapChain     = swapChain;

        _drawIndexed        = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_DrawIndexed((ID3D11DeviceContext*)context));
        _draw               = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_Draw((ID3D11DeviceContext*)context));
        _psSetShader        = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetShader((ID3D11DeviceContext*)context));
        _createPixelShader  = new(() => FfxD3D11Calls.D3D11_ID3D11Device_CreatePixelShader((ID3D11Device*)boundDevice));
        _createVertexShader = new(() => FfxD3D11Calls.D3D11_ID3D11Device_CreateVertexShader((ID3D11Device*)boundDevice));
        _createTexture2d    = new(() => FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D((ID3D11Device*)boundDevice));

        bool hooked = _drawIndexed.Hook(this, h_draw_indexed)
                   && _draw.Hook(this, h_draw)
                   && _psSetShader.Hook(this, h_ps_set_shader)
                   && _createPixelShader.Hook(this, h_create_pixel_shader)
                   && _createVertexShader.Hook(this, h_create_vertex_shader)
                   && _createTexture2d.Hook(this, h_create_texture2d);
        if (!hooked) _logger.Error("[rendering] D3D11 vtable hooks failed; rendering events will be missing");

        RenderingEvents.PlatformBound.Raise(Platform());
    }

    private PlatformBoundEventArgs Platform() => new()
    {
        Device        = _device,
        DeviceContext = _deviceContext,
        SwapChain     = _swapChain,
    };

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_draw_indexed(ID3D11DeviceContext* pDeviceContext, uint IndexCount, uint StartIndexLocation, int BaseVertexLocation)
    {
        RenderingEvents.DrawIndexed.Raise(new DrawIndexedEventArgs
        {
            IndexCount         = IndexCount,
            StartIndexLocation = StartIndexLocation,
            BaseVertexLocation = BaseVertexLocation,
            BoundPixelShader   = _boundPixelShader,
            DeviceContext      = (nint)pDeviceContext,
        });

        _drawIndexed!.Next(pDeviceContext, IndexCount, StartIndexLocation, BaseVertexLocation);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_draw(ID3D11DeviceContext* pDeviceContext, uint VertexCount, uint StartVertexLocation)
    {
        RenderingEvents.Draw.Raise(new DrawEventArgs
        {
            VertexCount         = VertexCount,
            StartVertexLocation = StartVertexLocation,
            BoundPixelShader    = _boundPixelShader,
            DeviceContext       = (nint)pDeviceContext,
        });

        _draw!.Next(pDeviceContext, VertexCount, StartVertexLocation);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_ps_set_shader(ID3D11DeviceContext* pDeviceContext, void* pPixelShader, nint ppClassInstances, uint NumClassInstances)
    {
        _boundPixelShader = (nint)pPixelShader;

        _psSetShader!.Next(pDeviceContext, pPixelShader, ppClassInstances, NumClassInstances);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private HRESULT h_create_pixel_shader(ID3D11Device* pDevice, void* pShaderBytecode, nuint BytecodeLength, nint pClassLinkage, void** ppPixelShader)
    {
        HRESULT hr = _createPixelShader!.Next(pDevice, pShaderBytecode, BytecodeLength, pClassLinkage, ppPixelShader);

        if (hr == HRESULT.S_OK && ppPixelShader != null && *ppPixelShader != null && pShaderBytecode != null)
        {
            RenderingEvents.PixelShaderCreated.Raise(new PixelShaderCreatedEventArgs
            {
                PixelShader = (nint)(*ppPixelShader),
                Bytecode    = new ReadOnlySpan<byte>(pShaderBytecode, (int)BytecodeLength),
            });
        }

        return hr;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private HRESULT h_create_vertex_shader(ID3D11Device* pDevice, void* pShaderBytecode, nuint BytecodeLength, nint pClassLinkage, void** ppVertexShader)
    {
        HRESULT hr = _createVertexShader!.Next(pDevice, pShaderBytecode, BytecodeLength, pClassLinkage, ppVertexShader);

        if (hr == HRESULT.S_OK && ppVertexShader != null && *ppVertexShader != null && pShaderBytecode != null)
        {
            RenderingEvents.VertexShaderCreated.Raise(new VertexShaderCreatedEventArgs
            {
                VertexShader = (nint)(*ppVertexShader),
                Bytecode     = new ReadOnlySpan<byte>(pShaderBytecode, (int)BytecodeLength),
            });
        }

        return hr;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private HRESULT h_create_texture2d(ID3D11Device* pDevice, D3D11_TEXTURE2D_DESC* pDesc, void* pInitialData, ID3D11Texture2D** ppTexture2D)
    {
        HRESULT hr = _createTexture2d!.Next(pDevice, pDesc, pInitialData, ppTexture2D);

        if (hr == HRESULT.S_OK && pDesc != null && ppTexture2D != null && *ppTexture2D != null)
        {
            var initialData = (D3D11_SUBRESOURCE_DATA*)pInitialData;

            RenderingEvents.TextureCreated.Raise(new TextureCreatedEventArgs
            {
                Texture     = (nint)(*ppTexture2D),
                Width       = pDesc->Width,
                Height      = pDesc->Height,
                Format      = (uint)pDesc->Format,
                InitialData = initialData != null && initialData->pSysMem != null
                    ? new ReadOnlySpan<byte>(initialData->pSysMem, Mip0ByteCount(pDesc, initialData))
                    : ReadOnlySpan<byte>.Empty,
            });
        }

        return hr;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private HRESULT h_present(nint pSwapChain, uint SyncInterval, uint Flags)
    {
        RenderingEvents.PresentCalled.Raise(new PresentCalledEventArgs());

        return _present!.Next(pSwapChain, SyncInterval, Flags);
    }

    // Bot: Block-compressed formats pitch by 4x4 block rows. DXGI 70..84 = BC1-BC5, 94..99 = BC6H/BC7.
    private static int Mip0ByteCount(D3D11_TEXTURE2D_DESC* desc, D3D11_SUBRESOURCE_DATA* initialData)
    {
        uint format = (uint)desc->Format;
        bool blockCompressed = (format >= 70 && format <= 84) || (format >= 94 && format <= 99);
        uint rows = blockCompressed ? (desc->Height + 3) / 4 : desc->Height;
        return (int)(initialData->SysMemPitch * rows);
    }
}
