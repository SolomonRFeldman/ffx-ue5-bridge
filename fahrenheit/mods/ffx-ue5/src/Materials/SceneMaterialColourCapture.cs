using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

namespace FfxUe5;

// Copies each draw's material parameter span out of cb0 into a slot the pack shader reads.
// GPU-to-GPU: reading a constant buffer on the CPU needs a staging copy and a Map, which stalls.
internal sealed unsafe class SceneMaterialColourCapture
{
    public const uint SpanBytes = 16;

    private readonly uint _slotCount;

    // Filled per draw from ConstantBufferShadow, uploaded once at publish.
    private byte[]? _colourStaging;
    private byte[]? _scalarStaging;
    private byte[]? _animStaging;

    private ID3D11Buffer* _buffer;
    private nint _shaderResourceView;

    // Publish order differs from capture order, so each published draw's slot is uploaded.
    private ID3D11Buffer* _slotBuffer;
    private nint _slotShaderResourceView;

    private ID3D11Buffer* _scalarBuffer;
    private nint _scalarShaderResourceView;

    // CHR_TEXTURE_ANIMATION's six UV rects plus the six layer weights, one block per anim slot.
    private ID3D11Buffer* _animBuffer;
    private nint _animShaderResourceView;

    // Which anim table slot each published draw uses, -1 for none.
    private ID3D11Buffer* _animSlotBuffer;
    private nint _animSlotShaderResourceView;

    public SceneMaterialColourCapture(uint slotCount) => _slotCount = slotCount;

    public nint ShaderResourceView => _shaderResourceView;
    public nint SlotShaderResourceView => _slotShaderResourceView;
    public nint ScalarShaderResourceView => _scalarShaderResourceView;
    public nint AnimShaderResourceView => _animShaderResourceView;
    public nint AnimSlotShaderResourceView => _animSlotShaderResourceView;

    public bool EnsureCreated(ID3D11Device* device)
    {
        if (_buffer != null) return true;
        if (device == null) return false;

        if (!TryCreateStructuredBuffer(device, SpanBytes, out _buffer, out _shaderResourceView))
            return false;

        if (!TryCreateStructuredBuffer(device, sizeof(uint), out _slotBuffer, out _slotShaderResourceView)
         || !TryCreateStructuredBuffer(device, SpanBytes, out _scalarBuffer, out _scalarShaderResourceView)
         || !TryCreateStructuredBuffer(device, SceneMaterialParameters.AnimBlockBytes,
                                       out _animBuffer, out _animShaderResourceView)
         || !TryCreateStructuredBuffer(device, sizeof(uint), out _animSlotBuffer, out _animSlotShaderResourceView))
        {
            Release();
            return false;
        }

        return true;
    }

    public void UpdateSlots(ID3D11DeviceContext* deviceContext, int* slots, uint count) =>
        UploadSlots(deviceContext, _slotBuffer, slots, count);

    public void UpdateAnimSlots(ID3D11DeviceContext* deviceContext, int* slots, uint count) =>
        UploadSlots(deviceContext, _animSlotBuffer, slots, count);

    private static void UploadSlots(
        ID3D11DeviceContext* deviceContext, ID3D11Buffer* buffer, int* slots, uint count)
    {
        if (buffer == null || count == 0) return;

        var box = new D3D11_BOX
        {
            left = 0, right = count * sizeof(uint),
            top  = 0, bottom = 1,
            front = 0, back = 1,
        };

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext).fnptr!(
            deviceContext, (ID3D11Resource*)buffer, 0, &box, slots, 0, 0);
    }

    private bool TryCreateStructuredBuffer(
        ID3D11Device* device, uint stride, out ID3D11Buffer* buffer, out nint view)
    {
        buffer = null;
        view = 0;

        var desc = new D3D11_BUFFER_DESC
        {
            ByteWidth           = _slotCount * stride,
            Usage               = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags           = D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE,
            MiscFlags           = D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,
            StructureByteStride = stride,
        };

        ID3D11Buffer* created = null;
        FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device).fnptr!(device, &desc, null, &created);
        if (created == null) return false;

        var viewDesc = new FfxD3D11Calls.FfxBufferSrvDesc
        {
            Format        = DXGI_FORMAT.DXGI_FORMAT_UNKNOWN,
            ViewDimension = 11, // D3D11_SRV_DIMENSION_BUFFEREX
            FirstElement  = 0,
            NumElements   = _slotCount,
            Flags         = 0,
        };

        nint created_view = 0;
        FfxD3D11Calls.D3D11_ID3D11Device_CreateShaderResourceView(device)
            .fnptr!(device, (ID3D11Resource*)created, &viewDesc, &created_view);

        if (created_view == 0)
        {
            FfxD3D11Calls.ComRelease((nint)created).fnptr!((nint)created);
            return false;
        }

        buffer = created;
        view = created_view;
        return true;
    }

    public void WriteColour(uint slot, byte* source) => Write(ref _colourStaging, slot, SpanBytes, source);

    public void WriteScalarBlock(uint slot, byte* source) => Write(ref _scalarStaging, slot, SpanBytes, source);

    public void WriteAnimBlock(uint slot, byte* source) =>
        Write(ref _animStaging, slot, SceneMaterialParameters.AnimBlockBytes, source);

    private void Write(ref byte[]? staging, uint slot, uint stride, byte* source)
    {
        if (slot >= _slotCount) return;

        staging ??= new byte[_slotCount * stride];

        fixed (byte* target = staging)
        {
            System.Buffer.MemoryCopy(source, target + slot * stride, stride, stride);
        }
    }

    // One UpdateSubresource per buffer for the whole frame. The per-draw CopySubresourceRegion this
    // replaces cost ~2.7us apiece in driver command and barrier overhead, for sixteen bytes.
    public void Upload(ID3D11DeviceContext* deviceContext, uint slotCount)
    {
        uint used = slotCount < _slotCount ? slotCount : _slotCount;
        if (used == 0) return;

        UploadRegion(deviceContext, _buffer,       _colourStaging, used * SpanBytes);
        UploadRegion(deviceContext, _scalarBuffer, _scalarStaging, used * SpanBytes);
        UploadRegion(deviceContext, _animBuffer,   _animStaging,   used * SceneMaterialParameters.AnimBlockBytes);
    }

    private static void UploadRegion(
        ID3D11DeviceContext* deviceContext, ID3D11Buffer* destination, byte[]? staging, uint bytes)
    {
        if (destination == null || staging == null || bytes == 0) return;

        var box = new D3D11_BOX
        {
            left = 0, right = bytes,
            top  = 0, bottom = 1,
            front = 0, back = 1,
        };

        fixed (byte* pointer = staging)
        {
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
                .fnptr!(deviceContext, (ID3D11Resource*)destination, 0, &box, pointer, bytes, bytes);
        }
    }

    public void Release()
    {
        if (_shaderResourceView != 0) FfxD3D11Calls.ComRelease(_shaderResourceView).fnptr!(_shaderResourceView);
        if (_buffer != null) FfxD3D11Calls.ComRelease((nint)_buffer).fnptr!((nint)_buffer);
        if (_slotShaderResourceView != 0) FfxD3D11Calls.ComRelease(_slotShaderResourceView).fnptr!(_slotShaderResourceView);
        if (_slotBuffer != null) FfxD3D11Calls.ComRelease((nint)_slotBuffer).fnptr!((nint)_slotBuffer);
        if (_scalarShaderResourceView != 0) FfxD3D11Calls.ComRelease(_scalarShaderResourceView).fnptr!(_scalarShaderResourceView);
        if (_scalarBuffer != null) FfxD3D11Calls.ComRelease((nint)_scalarBuffer).fnptr!((nint)_scalarBuffer);
        if (_animShaderResourceView != 0) FfxD3D11Calls.ComRelease(_animShaderResourceView).fnptr!(_animShaderResourceView);
        if (_animBuffer != null) FfxD3D11Calls.ComRelease((nint)_animBuffer).fnptr!((nint)_animBuffer);
        if (_animSlotShaderResourceView != 0) FfxD3D11Calls.ComRelease(_animSlotShaderResourceView).fnptr!(_animSlotShaderResourceView);
        if (_animSlotBuffer != null) FfxD3D11Calls.ComRelease((nint)_animSlotBuffer).fnptr!((nint)_animSlotBuffer);

        _shaderResourceView = 0;
        _buffer = null;
        _slotShaderResourceView = 0;
        _slotBuffer = null;
        _scalarShaderResourceView = 0;
        _scalarBuffer = null;
        _animShaderResourceView = 0;
        _animBuffer = null;
        _animSlotShaderResourceView = 0;
        _animSlotBuffer = null;
    }
}
