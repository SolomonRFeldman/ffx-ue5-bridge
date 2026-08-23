using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: The mirror's versioned publish ring: one shared colour+depth pair per slot, so the frame UE5 paired
// its camera with stays intact while later frames land in other slots. Slot is frameId % SlotCount;
// FFXSceneMirrorQuad selects the same slot from the camera channel's frameId.
internal sealed unsafe class SceneMirrorRing
{
    public const int SlotCount = 8;

    private const string ColourNameBase = "FFX_GPU_SceneMirrorColour";
    private const string DepthNameBase  = "FFX_GPU_SceneMirrorDepth";

    private struct Slot
    {
        public nint Colour;
        public nint Depth;
        public nint ColourHandle;
        public nint DepthHandle;
    }

    private readonly FhLogger _logger;
    private readonly MirrorFrameFence _fence;
    private readonly Slot[] _slots = new Slot[SlotCount];

    private bool _created;

    public SceneMirrorRing(FhLogger logger)
    {
        _logger = logger;
        _fence  = new MirrorFrameFence(logger);
    }

    public bool EnsureCreated(ID3D11Device* device, uint width, uint height)
    {
        if (_created) return true;
        if (device == null || width == 0 || height == 0) return false;

        if (!_fence.EnsureCreated(device)) return false;

        for (int i = 0; i < SlotCount; i++)
        {
            if (!CreateSlot(device, width, height, i))
            {
                Release();
                return false;
            }
        }

        _created = true;
        return true;
    }

    public void Publish(
        ID3D11DeviceContext* deviceContext, uint frameId,
        ID3D11Texture2D* colourSource, ID3D11Texture2D* depthSource)
    {
        if (!_created || colourSource == null || depthSource == null) return;

        Slot slot = _slots[frameId % SlotCount];
        Copy(deviceContext, slot.Colour, colourSource);
        Copy(deviceContext, slot.Depth, depthSource);

        _fence.Signal(deviceContext, frameId);
    }

    private static void Copy(ID3D11DeviceContext* deviceContext, nint destination, ID3D11Texture2D* source)
        => FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)destination, (ID3D11Resource*)source);

    private bool CreateSlot(ID3D11Device* device, uint width, uint height, int index)
        => TryCreateShared(
               device, width, height, DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM, $"{ColourNameBase}{index}",
               out _slots[index].Colour, out _slots[index].ColourHandle)
        && TryCreateShared(
               device, width, height, DXGI_FORMAT.DXGI_FORMAT_R32_FLOAT, $"{DepthNameBase}{index}",
               out _slots[index].Depth, out _slots[index].DepthHandle);

    private bool TryCreateShared(
        ID3D11Device* device, uint width, uint height, DXGI_FORMAT format, string sharedName,
        out nint texture, out nint sharedHandle)
    {
        texture      = 0;
        sharedHandle = 0;

        ID3D11Texture2D* created = MirrorTexture.Create(
            _logger, device, sharedName, width, height, format,
            D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE, shared: true);
        if (created == null) return false;

        if (!SharedResourceHandle.TryExport(
                (ID3D11Resource*)created, sharedName, out sharedHandle, out HRESULT exportResult))
        {
            _logger.Warning($"[scene-mirror] sharing '{sharedName}' failed: 0x{(uint)exportResult:X8}");
            MirrorTexture.Release((nint)created);
            return false;
        }

        texture = (nint)created;
        return true;
    }

    private void Release()
    {
        for (int i = 0; i < SlotCount; i++)
        {
            SharedResourceHandle.Close(_slots[i].ColourHandle);
            SharedResourceHandle.Close(_slots[i].DepthHandle);
            MirrorTexture.Release(_slots[i].Colour);
            MirrorTexture.Release(_slots[i].Depth);

            _slots[i] = default;
        }
    }
}
