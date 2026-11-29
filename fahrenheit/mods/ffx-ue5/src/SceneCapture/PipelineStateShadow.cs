using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Tracks the bound pipeline state as the game sets it, so the capture never polls the context.
// Every pointer is borrowed: valid for the draw being handled, and never released by a reader.
internal sealed unsafe class PipelineStateShadow
{
    public const int PixelShaderResourceSlots = 8;

    public nint VertexShader;
    public nint GeometryShader;

    public nint BlendState;
    public nint DepthStencilState;
    public uint StencilRef;

    public nint RenderTargetView;
    public nint DepthStencilView;
    public nint PixelConstantBuffer;

    public uint PrimitiveTopology;

    public readonly nint[] PixelShaderResources = new nint[PixelShaderResourceSlots];

    private readonly FhLogger _logger;

    private bool _installed;

    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_VSSetShader>?                               _vsSetShader;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_GSSetShader>?                               _gsSetShader;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_IASetPrimitiveTopology>?                    _iaSetPrimitiveTopology;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetBlendState>?                           _omSetBlendState;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetDepthStencilState>?                    _omSetDepthStencilState;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetRenderTargets>?                        _omSetRenderTargets;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews>? _omSetRenderTargetsAndUavs;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_PSSetConstantBuffers>?                      _psSetConstantBuffers;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_PSSetShaderResources>?                      _psSetShaderResources;

    public PipelineStateShadow(FhLogger logger) => _logger = logger;

    public bool IsTracking { get; private set; }

    public void Install(FhModule owner, ID3D11DeviceContext* deviceContext)
    {
        if (_installed || deviceContext == null) return;
        _installed = true;

        nint context = (nint)deviceContext;
        _vsSetShader               = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_VSSetShader((ID3D11DeviceContext*)context));
        _gsSetShader               = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader((ID3D11DeviceContext*)context));
        _iaSetPrimitiveTopology    = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_IASetPrimitiveTopology((ID3D11DeviceContext*)context));
        _omSetBlendState           = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetBlendState((ID3D11DeviceContext*)context));
        _omSetDepthStencilState    = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetDepthStencilState((ID3D11DeviceContext*)context));
        _omSetRenderTargets        = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets((ID3D11DeviceContext*)context));
        _omSetRenderTargetsAndUavs = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews((ID3D11DeviceContext*)context));
        _psSetConstantBuffers      = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetConstantBuffers((ID3D11DeviceContext*)context));
        _psSetShaderResources      = new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetShaderResources((ID3D11DeviceContext*)context));

        IsTracking =
            _vsSetShader.Hook(owner, h_vs_set_shader)
         && _gsSetShader.Hook(owner, h_gs_set_shader)
         && _iaSetPrimitiveTopology.Hook(owner, h_ia_set_primitive_topology)
         && _omSetBlendState.Hook(owner, h_om_set_blend_state)
         && _omSetDepthStencilState.Hook(owner, h_om_set_depth_stencil_state)
         && _omSetRenderTargets.Hook(owner, h_om_set_render_targets)
         && _omSetRenderTargetsAndUavs.Hook(owner, h_om_set_render_targets_and_uavs)
         && _psSetConstantBuffers.Hook(owner, h_ps_set_constant_buffers)
         && _psSetShaderResources.Hook(owner, h_ps_set_shader_resources);

        if (!IsTracking) _logger.Warning("[state-shadow] Could not hook the pipeline setters; captured draws will be misclassified");
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_vs_set_shader(
        ID3D11DeviceContext* deviceContext, nint shader, nint classInstances, uint classInstanceCount)
    {
        VertexShader = shader;

        _vsSetShader!.Next(deviceContext, shader, classInstances, classInstanceCount);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_gs_set_shader(
        ID3D11DeviceContext* deviceContext, nint shader, nint classInstances, uint classInstanceCount)
    {
        GeometryShader = shader;

        _gsSetShader!.Next(deviceContext, shader, classInstances, classInstanceCount);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_ia_set_primitive_topology(ID3D11DeviceContext* deviceContext, uint topology)
    {
        PrimitiveTopology = topology;

        _iaSetPrimitiveTopology!.Next(deviceContext, topology);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_om_set_blend_state(
        ID3D11DeviceContext* deviceContext, nint blendState, float* blendFactor, uint sampleMask)
    {
        BlendState = blendState;

        _omSetBlendState!.Next(deviceContext, blendState, blendFactor, sampleMask);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_om_set_depth_stencil_state(
        ID3D11DeviceContext* deviceContext, nint depthStencilState, uint stencilRef)
    {
        DepthStencilState = depthStencilState;
        StencilRef        = stencilRef;

        _omSetDepthStencilState!.Next(deviceContext, depthStencilState, stencilRef);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_om_set_render_targets(
        ID3D11DeviceContext*     deviceContext,
        uint                     numViews,
        ID3D11RenderTargetView** renderTargetViews,
        ID3D11DepthStencilView*  depthStencilView)
    {
        RenderTargetView = numViews > 0 && renderTargetViews != null ? (nint)renderTargetViews[0] : 0;
        DepthStencilView = (nint)depthStencilView;

        _omSetRenderTargets!.Next(deviceContext, numViews, renderTargetViews, depthStencilView);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_om_set_render_targets_and_uavs(
        ID3D11DeviceContext* deviceContext, uint numRenderTargets, nint* renderTargetViews,
        nint depthStencilView, uint uavStartSlot, uint numUavs, nint* unorderedAccessViews,
        uint* uavInitialCounts)
    {
        // Bot: D3D11_KEEP_RENDER_TARGETS_AND_DEPTH_STENCIL leaves the existing targets alone.
        if (numRenderTargets != 0xFFFFFFFF)
        {
            RenderTargetView = numRenderTargets > 0 && renderTargetViews != null ? renderTargetViews[0] : 0;
            DepthStencilView = depthStencilView;
        }

        _omSetRenderTargetsAndUavs!.Next(deviceContext, numRenderTargets, renderTargetViews, depthStencilView,
                    uavStartSlot, numUavs, unorderedAccessViews, uavInitialCounts);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_ps_set_constant_buffers(
        ID3D11DeviceContext* deviceContext, uint startSlot, uint numBuffers, nint* constantBuffers)
    {
        if (startSlot == 0 && numBuffers > 0)
            PixelConstantBuffer = constantBuffers != null ? constantBuffers[0] : 0;

        _psSetConstantBuffers!.Next(deviceContext, startSlot, numBuffers, constantBuffers);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_ps_set_shader_resources(
        ID3D11DeviceContext* deviceContext, uint startSlot, uint numViews, nint* shaderResourceViews)
    {
        for (uint i = 0; i < numViews; i++)
        {
            uint slot = startSlot + i;
            if (slot >= PixelShaderResourceSlots) break;

            PixelShaderResources[slot] = shaderResourceViews != null ? shaderResourceViews[i] : 0;
        }

        _psSetShaderResources!.Next(deviceContext, startSlot, numViews, shaderResourceViews);
    }

    public nint PixelShaderResource(int slot) =>
        (uint)slot < PixelShaderResourceSlots ? PixelShaderResources[slot] : 0;
}
