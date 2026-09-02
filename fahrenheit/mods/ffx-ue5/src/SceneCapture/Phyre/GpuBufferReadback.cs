using System;
using System.Collections.Generic;
using System.Threading;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads live D3D11 buffers back to the CPU through staging copies. The game thread requests the
// buffers held in Phyre's slots; the copies run inside one of FFX's draws, where FFX itself is using
// the immediate context, so they never race its rendering. Map waits for the GPU: dev dump only.
internal sealed unsafe class GpuBufferReadback
{
    private const uint MapRead       = 1;          // D3D11_MAP_READ
    private const uint CpuAccessRead = 0x20000;    // D3D11_CPU_ACCESS_READ

    private readonly Lock _lock = new();

    private readonly List<(nint Slot, nint Buffer)> _requested = new();
    private readonly Dictionary<nint, byte[]>       _results   = new();

    private ID3D11Device* _device;

    private volatile bool _pending;
    private volatile bool _done;

    public bool IsReady => _device != null;

    public void OnPlatformBound(nint device) => _device = (ID3D11Device*)device;

    // Bot: Game thread. Each buffer is held until its copy is done, so FFX releasing it meanwhile is safe.
    public void Request(IEnumerable<nint> slots)
    {
        lock (_lock)
        {
            Clear();

            foreach (nint slot in slots)
            {
                nint buffer = *(nint*)slot;
                if (buffer == 0) continue;

                FfxD3D11Calls.ComAddRef(buffer).fnptr!(buffer);
                _requested.Add((slot, buffer));
            }

            _pending = true;
        }
    }

    // Bot: Draw thread, before FFX's own draw call.
    public void OnDraw(nint context)
    {
        if (!_pending) return;

        lock (_lock)
        {
            if (!_pending) return;

            foreach ((nint slot, nint buffer) in _requested)
            {
                _results[slot] = Read((ID3D11DeviceContext*)context, buffer);
                Release(buffer);
            }

            _requested.Clear();
            _pending = false;
            _done    = true;
        }
    }

    // Bot: Game thread. Results are keyed by slot.
    public bool TryTake(out Dictionary<nint, byte[]> results)
    {
        results = new();
        if (!_done) return false;

        lock (_lock)
        {
            results = new(_results);
            Clear();
            return true;
        }
    }

    public void Cancel()
    {
        lock (_lock) Clear();
    }

    private void Clear()
    {
        foreach ((nint _, nint buffer) in _requested) Release(buffer);

        _requested.Clear();
        _results.Clear();
        _pending = false;
        _done    = false;
    }

    private byte[] Read(ID3D11DeviceContext* context, nint buffer)
    {
        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc((ID3D11Buffer*)buffer).fnptr!((ID3D11Buffer*)buffer, &desc);

        ID3D11Buffer* staging = CreateStaging(desc.ByteWidth);
        try
        {
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(context)
                .fnptr!(context, (ID3D11Resource*)staging, (ID3D11Resource*)buffer);

            FfxD3D11Calls.FfxMappedSubresource mapped;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_Map(context).fnptr!(context, (ID3D11Resource*)staging, 0, MapRead, 0, &mapped);

            byte[] data = new ReadOnlySpan<byte>(mapped.pData, (int)desc.ByteWidth).ToArray();
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_Unmap(context).fnptr!(context, (ID3D11Resource*)staging, 0);
            return data;
        }
        finally
        {
            Release((nint)staging);
        }
    }

    private ID3D11Buffer* CreateStaging(uint byteWidth)
    {
        D3D11_BUFFER_DESC desc = new()
        {
            ByteWidth      = byteWidth,
            Usage          = D3D11_USAGE.D3D11_USAGE_STAGING,
            CPUAccessFlags = (D3D11_CPU_ACCESS_FLAG)CpuAccessRead,
        };

        ID3D11Buffer* created = null;
        FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(_device).fnptr!(_device, &desc, null, &created);
        return created;
    }

    private static void Release(nint unknown) => FfxD3D11Calls.ComRelease(unknown).fnptr!(unknown);
}
