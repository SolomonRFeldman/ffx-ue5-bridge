using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Records the raw bytes CreateBuffer receives while armed, keyed by the address of the out
// parameter Phyre passes - which is the data block's m_buffers.m_u slot, so a captured buffer can be
// matched back to the segment that owns it. One capture, and one CreateBuffer hook, serves every extractor: each arms,
// loads and collects within one call on the game thread, so they never overlap.
internal sealed unsafe class VertexBufferCapture
{
    public static VertexBufferCapture Shared { get; } = new();

    private readonly object _lock = new();

    private readonly List<(byte[] Data, nint OutSlot)> _captured = new();

    private bool _armed;
    private bool _installed;

    private ID3D11Device* _device;
    private FhLogger?     _logger;

    private VertexBufferCapture() { }

    public bool IsReady => _device != null && _installed;

    public void OnPlatformBound(FhModule owner, FhLogger logger, nint device)
    {
        if (_installed) return;

        _logger    = logger;
        _device    = (ID3D11Device*)device;
        _installed = FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(_device).hook(owner, h_create_buffer);

        if (!_installed) logger.Warning("[buffer-capture] CreateBuffer hook failed; extraction unavailable.");
    }

    public void Arm()
    {
        lock (_lock)
        {
            _captured.Clear();
            _armed = true;
        }
    }

    public Dictionary<nint, byte[]> Collect()
    {
        Dictionary<nint, byte[]> bySlot = new();

        lock (_lock)
        {
            _armed = false;
            foreach ((byte[] data, nint slot) in _captured)
            {
                if (slot != 0) bySlot[slot] = data;
            }
            _captured.Clear();
        }

        return bySlot;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvStdcall) ])]
    private HRESULT h_create_buffer(
        ID3D11Device*           device,
        D3D11_BUFFER_DESC*      desc,
        D3D11_SUBRESOURCE_DATA* initialData,
        ID3D11Buffer**          buffer)
    {
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device)
            .chain_from(h_create_buffer)
            .fnptr!(device, desc, initialData, buffer);

        if (hr == HRESULT.S_OK && desc != null && initialData != null && initialData->pSysMem != null)
        {
            // Bot: An exception must not leave this detour: it would unwind into D3D11 and end the process.
            try
            {
                lock (_lock)
                {
                    if (_armed)
                    {
                        byte[] data = new ReadOnlySpan<byte>(initialData->pSysMem, (int)desc->ByteWidth).ToArray();
                        _captured.Add((data, (nint)buffer));
                    }
                }
            }
            catch (Exception ex)
            {
                _logger!.Error($"[buffer-capture] capturing a {desc->ByteWidth}-byte buffer threw: {ex}");
            }
        }

        return hr;
    }
}
