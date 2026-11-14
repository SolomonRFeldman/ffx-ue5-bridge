using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Keeps a CPU copy of the constant buffers the capture reads, taken as the game writes them. The
// obvious alternative - a CopySubresourceRegion per draw - measured at 59% of FFX's GPU frame, since
// each 16-byte copy costs a driver command and a barrier rather than the bytes it moves.
internal sealed unsafe class ConstantBufferShadow
{
    private const uint MaxTrackedBytes = 8192;

    private const int MappedSlots = 8;

    private readonly nint[] _mappedResource = new nint[MappedSlots];
    private readonly nint[] _mappedData     = new nint[MappedSlots];

    private readonly Dictionary<nint, uint>   _sizes  = new();
    private readonly Dictionary<nint, byte[]> _shadow = new();

    private readonly FhLogger _logger;

    private bool _installed;

    // Bot: Looked up once; see RenderingHooksModule.
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_Map?               _mapNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_Unmap?             _unmapNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_UpdateSubresource? _updateSubresourceNext;

    public ConstantBufferShadow(FhLogger logger) => _logger = logger;

    public void Install(FhModule owner, ID3D11DeviceContext* deviceContext)
    {
        if (_installed || deviceContext == null) return;
        _installed = true;

        bool ok = FfxD3D11Calls.D3D11_ID3D11DeviceContext_Map(deviceContext).hook(owner, h_map)
               && FfxD3D11Calls.D3D11_ID3D11DeviceContext_Unmap(deviceContext).hook(owner, h_unmap)
               && FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
                      .hook(owner, h_update_subresource);

        if (!ok) _logger.Warning("[cb-shadow] Could not hook the constant buffer write path; materials will not resolve");
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private HRESULT h_map(
        ID3D11DeviceContext*               deviceContext,
        ID3D11Resource*                    resource,
        uint                               subresource,
        uint                               mapType,
        uint                               mapFlags,
        FfxD3D11Calls.FfxMappedSubresource* mapped)
    {
        HRESULT hr = (_mapNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_Map(deviceContext)
            .chain_from(h_map).fnptr!)(deviceContext, resource, subresource, mapType, mapFlags, mapped);

        if (hr != HRESULT.S_OK || subresource != 0 || mapped == null || mapped->pData == null) return hr;

        for (int i = 0; i < MappedSlots; i++)
        {
            if (_mappedResource[i] != 0) continue;

            _mappedResource[i] = (nint)resource;
            _mappedData[i]     = (nint)mapped->pData;
            break;
        }

        return hr;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_unmap(ID3D11DeviceContext* deviceContext, ID3D11Resource* resource, uint subresource)
    {
        if (subresource == 0)
        {
            for (int i = 0; i < MappedSlots; i++)
            {
                if (_mappedResource[i] != (nint)resource) continue;

                Snapshot((nint)resource, _mappedData[i], 0, 0);

                _mappedResource[i] = 0;
                _mappedData[i]     = 0;
                break;
            }
        }

        (_unmapNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_Unmap(deviceContext)
            .chain_from(h_unmap).fnptr!)(deviceContext, resource, subresource);
    }

    // Bot: The path a USAGE_DEFAULT constant buffer takes. FFX never maps its pixel cb0 - measured,
    // 146k unmaps in a run and not one of them this buffer - so this is where its material
    // parameters actually arrive. D3D11_BOX is six UINTs; for a buffer only left and right mean
    // anything, and they are byte offsets.
    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_update_subresource(
        ID3D11DeviceContext* deviceContext,
        ID3D11Resource*      destination,
        uint                 subresource,
        void*                box,
        void*                source,
        uint                 sourceRowPitch,
        uint                 sourceDepthPitch)
    {
        if (subresource == 0 && source != null)
        {
            uint* edges  = (uint*)box;
            uint  offset = edges == null ? 0 : edges[0];
            uint  bytes  = edges == null ? 0 : edges[3] - edges[0];

            Snapshot((nint)destination, (nint)source, offset, bytes);
        }

        (_updateSubresourceNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
            .chain_from(h_update_subresource)
            .fnptr!)(deviceContext, destination, subresource, box, source, sourceRowPitch, sourceDepthPitch);
    }

    private void Snapshot(nint buffer, nint data, uint offset, uint bytes)
    {
        if (data == 0 || !_sizes.TryGetValue(buffer, out uint width)) return;

        if (bytes == 0) bytes = width;
        if (offset + bytes > width) return;

        byte[] destination = Destination(buffer, width);

        fixed (byte* target = destination)
        {
            System.Buffer.MemoryCopy((void*)data, target + offset, width - offset, bytes);
        }
    }

    private byte[] Destination(nint buffer, uint width)
    {
        if (_shadow.TryGetValue(buffer, out byte[]? existing) && existing.Length == width) return existing;

        byte[] created = new byte[width];
        _shadow[buffer] = created;
        return created;
    }

    public void Track(nint buffer, uint byteWidth)
    {
        if (buffer == 0 || byteWidth == 0 || byteWidth > MaxTrackedBytes) return;

        _sizes[buffer] = byteWidth;
    }

    public bool TryRead(nint buffer, uint offset, uint bytes, byte* destination)
    {
        if (!_shadow.TryGetValue(buffer, out byte[]? source) || offset + bytes > (uint)source.Length)
            return false;

        fixed (byte* origin = source)
        {
            System.Buffer.MemoryCopy(origin + offset, destination, bytes, bytes);
        }
        return true;
    }
}
