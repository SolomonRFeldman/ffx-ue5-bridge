using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: One shared render target per MirrorFrame slot, named {nameBase}{slot} for UE5 to open.
internal sealed unsafe class SharedRenderTargetRing
{
    private struct Slot
    {
        public nint Texture;
        public nint SharedHandle;
        public nint View;
    }

    private readonly FhLogger _logger;
    private readonly string _nameBase;
    private readonly DXGI_FORMAT _format;
    private readonly Slot[] _slots = new Slot[MirrorFrame.SlotCount];

    public SharedRenderTargetRing(FhLogger logger, string nameBase, DXGI_FORMAT format)
    {
        _logger   = logger;
        _nameBase = nameBase;
        _format   = format;
    }

    public bool IsCreated { get; private set; }

    public ID3D11Resource* Texture(int slot) => (ID3D11Resource*)_slots[slot].Texture;

    public ID3D11RenderTargetView* View(int slot) => (ID3D11RenderTargetView*)_slots[slot].View;

    public bool EnsureCreated(ID3D11Device* device, uint width, uint height)
    {
        if (IsCreated) return true;

        for (int i = 0; i < MirrorFrame.SlotCount; i++)
        {
            if (!TryCreateSlot(device, width, height, i))
            {
                Release();
                return false;
            }
        }

        IsCreated = true;
        return true;
    }

    public void Clear(ID3D11DeviceContext* deviceContext, int slot, float* value)
        => FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView(deviceContext)
            .fnptr!(deviceContext, View(slot), value);

    private bool TryCreateSlot(ID3D11Device* device, uint width, uint height, int index)
    {
        ref Slot slot = ref _slots[index];
        string sharedName = $"{_nameBase}{index}";

        ID3D11Texture2D* texture = MirrorTexture.Create(
            _logger, device, sharedName, width, height, _format,
            D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE, shared: true);
        if (texture == null) return false;
        slot.Texture = (nint)texture;

        if (!SharedResourceHandle.TryExport((ID3D11Resource*)texture, sharedName, out slot.SharedHandle, out HRESULT hr))
        {
            _logger.Warning($"[mirror-ring] sharing '{sharedName}' failed: 0x{(uint)hr:X8}");
            return false;
        }

        ID3D11RenderTargetView* view = null;
        hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateRenderTargetView(device)
            .fnptr!(device, (ID3D11Resource*)texture, null, &view);
        if (hr != HRESULT.S_OK || view == null)
        {
            _logger.Warning($"[mirror-ring] '{sharedName}' CreateRenderTargetView failed: 0x{(uint)hr:X8}");
            return false;
        }

        slot.View = (nint)view;
        return true;
    }

    private void Release()
    {
        for (int i = 0; i < MirrorFrame.SlotCount; i++)
        {
            MirrorTexture.Release(_slots[i].View);
            SharedResourceHandle.Close(_slots[i].SharedHandle);
            MirrorTexture.Release(_slots[i].Texture);
            _slots[i] = default;
        }
    }
}
