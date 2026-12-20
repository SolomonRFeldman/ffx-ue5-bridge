using System;
using System.Collections.Generic;
using System.Threading;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads live D3D11 buffers back to the CPU through staging copies, never waiting on the GPU. The game thread
// requests the buffers held in Phyre's slots; one of FFX's draws issues the copies, and later draws collect each one
// once the GPU has finished it. Both run where FFX itself is using the immediate context, so they never race its
// rendering. A buffer that can't be copied or mapped is left out of the results.
internal sealed unsafe class GpuBufferReadback
{
    private const uint MapRead       = 1;          // D3D11_MAP_READ
    private const uint MapDoNotWait  = 0x100000;   // D3D11_MAP_FLAG_DO_NOT_WAIT
    private const uint CpuAccessRead = 0x20000;    // D3D11_CPU_ACCESS_READ

    private static readonly HRESULT WasStillDrawing = new(unchecked((int)0x887A000A)); // DXGI_ERROR_WAS_STILL_DRAWING

    private readonly Lock _lock = new();

    private readonly List<(nint Slot, nint Buffer)>                   _requested = new();
    private readonly List<(nint Slot, nint Staging, uint ByteWidth)> _copying   = new();
    private readonly Dictionary<nint, byte[]>                         _results   = new();

    private ID3D11Device* _device;
    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_Map>? _map;

    private volatile bool _pending;
    private volatile bool _done;

    public bool IsReady => _device != null;

    public void OnPlatformBound(nint device) => _device = (ID3D11Device*)device;

    // Bot: Game thread. Each buffer is held until its copy is issued, so FFX releasing it meanwhile is safe.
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

            ID3D11DeviceContext* deviceContext = (ID3D11DeviceContext*)context;
            if (_requested.Count > 0)
            {
                IssueCopies(deviceContext);
                return;
            }

            CollectFinished(deviceContext);
            if (_copying.Count > 0) return;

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
        foreach ((nint _, nint staging, uint _) in _copying) Release(staging);

        _requested.Clear();
        _copying.Clear();
        _results.Clear();
        _pending = false;
        _done    = false;
    }

    private void IssueCopies(ID3D11DeviceContext* context)
    {
        foreach ((nint slot, nint buffer) in _requested)
        {
            D3D11_BUFFER_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc((ID3D11Buffer*)buffer).fnptr!((ID3D11Buffer*)buffer, &desc);

            ID3D11Buffer* staging = CreateStaging(desc.ByteWidth);
            if (staging != null)
            {
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(context)
                    .fnptr!(context, (ID3D11Resource*)staging, (ID3D11Resource*)buffer);
                _copying.Add((slot, (nint)staging, desc.ByteWidth));
            }
            Release(buffer);
        }

        _requested.Clear();
    }

    // Bot: In issue order, stopping at the first copy the GPU hasn't finished; the later ones were queued after it.
    private void CollectFinished(ID3D11DeviceContext* context)
    {
        nint contextAddress = (nint)context;
        _map ??= new(() => FfxD3D11Calls.D3D11_ID3D11DeviceContext_Map((ID3D11DeviceContext*)contextAddress));

        while (_copying.Count > 0)
        {
            (nint slot, nint staging, uint byteWidth) = _copying[0];

            FfxD3D11Calls.FfxMappedSubresource mapped;
            HRESULT hr = _map.Function(context, (ID3D11Resource*)staging, 0, MapRead, MapDoNotWait, &mapped);
            if (hr == WasStillDrawing) return;

            if (hr.Succeeded)
            {
                _results[slot] = new ReadOnlySpan<byte>(mapped.pData, (int)byteWidth).ToArray();
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_Unmap(context).fnptr!(context, (ID3D11Resource*)staging, 0);
            }

            Release(staging);
            _copying.RemoveAt(0);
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
