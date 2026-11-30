using System;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: A shared timeline fence whose value is the newest frameId whose mirror textures have completed on
// the GPU, so UE5 never consumes a frame whose pixels are not provably in its pool entries.
internal sealed unsafe class MirrorFrameFence
{
    public const string SharedName = "FFX_GPU_SceneMirrorFence";

    private static readonly Guid IID_ID3D11Device5        = new("8ffde202-a0e7-45df-9e01-e837801b5ea0");
    private static readonly Guid IID_ID3D11DeviceContext4 = new("917600da-f58c-4c33-98d8-3e15b390fa24");
    private static readonly Guid IID_ID3D11Fence          = new("affde9d1-1df7-4bb7-8a34-0f46251dab80");

    private const uint FenceFlagShared  = 0x2;   // Bot: D3D11_FENCE_FLAG_SHARED
    private const uint GenericAllAccess = 0x10000000;

    // Bot: A shared fence reads UINT64_MAX for good once a process that opened it dies mid-use, as the editor does
    // when it's killed. The name can't be reused until UE5 lets go of the dead one, so creating it retries on an
    // interval.
    private const ulong DeadFenceValue      = ulong.MaxValue;
    private const int   CreateRetryInterval = 1000;

    private readonly FhLogger _logger;

    private nint _device;
    private nint _fence;
    private nint _sharedHandle;
    private nint _context4;
    private int  _nextCreateTick;

    public MirrorFrameFence(FhLogger logger)
    {
        _logger         = logger;
        _nextCreateTick = Environment.TickCount;
    }

    public bool EnsureCreated(ID3D11Device* device)
    {
        if (_fence != 0) return true;
        if (device == null) return false;

        _device = (nint)device;
        return TryCreateWhenDue();
    }

    public void Signal(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        if (deviceContext == null) return;
        if (_fence != 0 && CompletedValue() == DeadFenceValue)
        {
            _logger.Warning("[mirror-fence] the shared fence died with a process that had it open; sharing a new one");
            ReleaseFence();
            _nextCreateTick = Environment.TickCount;
        }
        if (_fence == 0 && !TryCreateWhenDue()) return;

        if (_context4 == 0)
        {
            void* context4 = QueryInterface((nint)deviceContext, IID_ID3D11DeviceContext4, "ID3D11DeviceContext4");
            if (context4 == null)
            {
                ReleaseFence();
                return;
            }
            _context4 = (nint)context4;
        }

        FfxD3D11Calls.D3D11_ID3D11DeviceContext4_Signal(_context4).fnptr!(_context4, _fence, frameId);

        // Bot: UE5's GPU waits on this fence, so the signal is submitted now rather than whenever FFX next submits.
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_Flush(deviceContext).fnptr!(deviceContext);
    }

    private ulong CompletedValue() => FfxD3D11Calls.D3D11_ID3D11Fence_GetCompletedValue(_fence).fnptr!(_fence);

    private bool TryCreateWhenDue()
    {
        if (_device == 0 || unchecked(Environment.TickCount - _nextCreateTick) < 0) return false;

        _nextCreateTick = unchecked(Environment.TickCount + CreateRetryInterval);
        return TryCreate();
    }

    private bool TryCreate()
    {
        void* device5 = QueryInterface(_device, IID_ID3D11Device5, "ID3D11Device5");
        if (device5 == null) return false;

        try
        {
            Guid fenceIid = IID_ID3D11Fence;
            void* fence = null;
            HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device5_CreateFence((nint)device5)
                .fnptr!((nint)device5, 0, FenceFlagShared, &fenceIid, &fence);
            if (hr != HRESULT.S_OK || fence == null)
            {
                _logger.Warning($"[mirror-fence] CreateFence failed: 0x{(uint)hr:X8}");
                return false;
            }
            _fence = (nint)fence;

            nint exported = 0;
            fixed (char* name = SharedName)
            {
                hr = FfxD3D11Calls.D3D11_ID3D11Fence_CreateSharedHandle(_fence)
                    .fnptr!(_fence, null, GenericAllAccess, name, &exported);
            }
            if (hr != HRESULT.S_OK || exported == 0)
            {
                _logger.Warning($"[mirror-fence] fence CreateSharedHandle failed: 0x{(uint)hr:X8}");
                ReleaseFence();
                return false;
            }
            _sharedHandle = exported;

            _logger.Info($"[mirror-fence] completion fence shared as '{SharedName}'");
            return true;
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device5).fnptr!((nint)device5);
        }
    }

    private void* QueryInterface(nint unknown, Guid iid, string name)
    {
        void* result = null;
        int hr = FfxD3D11Calls.ComQueryInterface(unknown).fnptr!(unknown, &iid, &result);
        if (hr >= 0 && result != null) return result;

        _logger.Warning($"[mirror-fence] {name} unavailable (0x{(uint)hr:X8}); the mirror layer cannot publish");
        return null;
    }

    private void ReleaseFence()
    {
        SharedResourceHandle.Close(_sharedHandle);
        _sharedHandle = 0;
        FfxD3D11Calls.ComRelease(_fence).fnptr!(_fence);
        _fence = 0;
    }
}
