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

    public nint RenderTargetView;
    public nint DepthStencilView;
    public nint PixelConstantBuffer;

    public uint PrimitiveTopology;

    public readonly nint[] PixelShaderResources = new nint[PixelShaderResourceSlots];

    private readonly FhLogger _logger;

    private bool _installed;

    // Bot: Looked up once; see RenderingHooksModule.
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_VSSetShader?                               _vsSetShaderNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_GSSetShader?                               _gsSetShaderNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_IASetPrimitiveTopology?                    _iaSetPrimitiveTopologyNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetBlendState?                           _omSetBlendStateNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetDepthStencilState?                    _omSetDepthStencilStateNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetRenderTargets?                        _omSetRenderTargetsNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews? _omSetRenderTargetsAndUavsNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_PSSetConstantBuffers?                      _psSetConstantBuffersNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_PSSetShaderResources?                      _psSetShaderResourcesNext;

    public PipelineStateShadow(FhLogger logger) => _logger = logger;

    public bool IsTracking { get; private set; }

    public void Install(FhModule owner, ID3D11DeviceContext* deviceContext)
    {
        if (_installed || deviceContext == null) return;
        _installed = true;

        IsTracking =
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_VSSetShader(deviceContext).hook(owner, h_vs_set_shader)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext).hook(owner, h_gs_set_shader)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_IASetPrimitiveTopology(deviceContext).hook(owner, h_ia_set_primitive_topology)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetBlendState(deviceContext).hook(owner, h_om_set_blend_state)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetDepthStencilState(deviceContext).hook(owner, h_om_set_depth_stencil_state)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(deviceContext).hook(owner, h_om_set_render_targets)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews(deviceContext).hook(owner, h_om_set_render_targets_and_uavs)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetConstantBuffers(deviceContext).hook(owner, h_ps_set_constant_buffers)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetShaderResources(deviceContext).hook(owner, h_ps_set_shader_resources);

        if (!IsTracking) _logger.Warning("[state-shadow] Could not hook the pipeline setters; captured draws will be misclassified");
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_vs_set_shader(
        ID3D11DeviceContext* deviceContext, nint shader, nint classInstances, uint classInstanceCount)
    {
        VertexShader = shader;

        (_vsSetShaderNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_VSSetShader(deviceContext)
            .chain_from(h_vs_set_shader).fnptr!)(deviceContext, shader, classInstances, classInstanceCount);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_gs_set_shader(
        ID3D11DeviceContext* deviceContext, nint shader, nint classInstances, uint classInstanceCount)
    {
        GeometryShader = shader;

        (_gsSetShaderNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext)
            .chain_from(h_gs_set_shader).fnptr!)(deviceContext, shader, classInstances, classInstanceCount);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_ia_set_primitive_topology(ID3D11DeviceContext* deviceContext, uint topology)
    {
        PrimitiveTopology = topology;

        (_iaSetPrimitiveTopologyNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_IASetPrimitiveTopology(deviceContext)
            .chain_from(h_ia_set_primitive_topology).fnptr!)(deviceContext, topology);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_om_set_blend_state(
        ID3D11DeviceContext* deviceContext, nint blendState, float* blendFactor, uint sampleMask)
    {
        BlendState = blendState;

        (_omSetBlendStateNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetBlendState(deviceContext)
            .chain_from(h_om_set_blend_state).fnptr!)(deviceContext, blendState, blendFactor, sampleMask);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_om_set_depth_stencil_state(
        ID3D11DeviceContext* deviceContext, nint depthStencilState, uint stencilRef)
    {
        DepthStencilState = depthStencilState;

        (_omSetDepthStencilStateNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetDepthStencilState(deviceContext)
            .chain_from(h_om_set_depth_stencil_state).fnptr!)(deviceContext, depthStencilState, stencilRef);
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

        (_omSetRenderTargetsNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(deviceContext)
            .chain_from(h_om_set_render_targets)
            .fnptr!)(deviceContext, numViews, renderTargetViews, depthStencilView);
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

        (_omSetRenderTargetsAndUavsNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews(deviceContext)
            .chain_from(h_om_set_render_targets_and_uavs)
            .fnptr!)(deviceContext, numRenderTargets, renderTargetViews, depthStencilView,
                    uavStartSlot, numUavs, unorderedAccessViews, uavInitialCounts);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_ps_set_constant_buffers(
        ID3D11DeviceContext* deviceContext, uint startSlot, uint numBuffers, nint* constantBuffers)
    {
        if (startSlot == 0 && numBuffers > 0)
            PixelConstantBuffer = constantBuffers != null ? constantBuffers[0] : 0;

        (_psSetConstantBuffersNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetConstantBuffers(deviceContext)
            .chain_from(h_ps_set_constant_buffers)
            .fnptr!)(deviceContext, startSlot, numBuffers, constantBuffers);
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

        (_psSetShaderResourcesNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetShaderResources(deviceContext)
            .chain_from(h_ps_set_shader_resources)
            .fnptr!)(deviceContext, startSlot, numViews, shaderResourceViews);
    }

    public nint PixelShaderResource(int slot) =>
        (uint)slot < PixelShaderResourceSlots ? PixelShaderResources[slot] : 0;
}
