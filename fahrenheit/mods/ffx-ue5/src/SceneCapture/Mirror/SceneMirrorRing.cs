using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: The mirror's versioned publish ring: one shared colour+depth pair per slot, so the frame UE5 paired its camera
// with stays intact while later frames go into other slots. Colour is drawn into directly; depth is a plain R32_FLOAT
// copy of the replays' depth buffer, so UE5 never opens a depth-stencil texture.
internal sealed unsafe class SceneMirrorRing
{
    private readonly FhLogger _logger;
    private readonly SharedRenderTargetRing _colour;
    private readonly SharedRenderTargetRing _depth;

    public SceneMirrorRing(FhLogger logger)
    {
        _logger = logger;
        _colour = new SharedRenderTargetRing(logger, "FFX_GPU_SceneMirrorColour", DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM);
        _depth  = new SharedRenderTargetRing(logger, "FFX_GPU_SceneMirrorDepth", DXGI_FORMAT.DXGI_FORMAT_R32_FLOAT);
    }

    public bool IsCreated => _colour.IsCreated && _depth.IsCreated;

    public ID3D11RenderTargetView* ColourView(int slot) => _colour.View(slot);

    public bool EnsureCreated(ID3D11Device* device, uint width, uint height)
    {
        if (IsCreated) return true;
        if (device == null || width == 0 || height == 0) return false;

        if (!_colour.EnsureCreated(device, width, height) || !_depth.EnsureCreated(device, width, height)) return false;

        _logger.Info($"[scene-mirror] {MirrorFrame.SlotCount} ring slots created at {width}x{height}");
        return true;
    }

    public void PublishDepth(ID3D11DeviceContext* deviceContext, int slot, ID3D11Texture2D* depthSource)
        => FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, _depth.Texture(slot), (ID3D11Resource*)depthSource);

    public void ClearColour(ID3D11DeviceContext* deviceContext, int slot, ClearColour colour)
    {
        float* rgba = stackalloc float[4] { colour.R, colour.G, colour.B, colour.A };
        _colour.Clear(deviceContext, slot, rgba);
    }

    public void ClearDepth(ID3D11DeviceContext* deviceContext, int slot)
    {
        float* far = stackalloc float[4] { 1.0f, 1.0f, 1.0f, 1.0f };
        _depth.Clear(deviceContext, slot, far);
    }
}
