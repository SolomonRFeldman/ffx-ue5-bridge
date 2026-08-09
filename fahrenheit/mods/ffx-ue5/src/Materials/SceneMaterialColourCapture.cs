using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

namespace FfxUe5;

// Copies each draw's material parameter span out of cb0 into a slot the pack shader reads.
// GPU-to-GPU: reading a constant buffer on the CPU needs a staging copy and a Map, which stalls.
internal sealed unsafe class SceneMaterialColourCapture
{
    public const uint SpanBytes = 16;

    private readonly uint _slotCount;

    private ID3D11Buffer* _buffer;
    private nint _shaderResourceView;

    // Publish order differs from capture order, so each published draw's slot is uploaded.
    private ID3D11Buffer* _slotBuffer;
    private nint _slotShaderResourceView;

    private ID3D11Buffer* _scalarBuffer;
    private nint _scalarShaderResourceView;

    public SceneMaterialColourCapture(uint slotCount) => _slotCount = slotCount;

    public nint ShaderResourceView => _shaderResourceView;
    public nint SlotShaderResourceView => _slotShaderResourceView;
    public nint ScalarShaderResourceView => _scalarShaderResourceView;

    public bool EnsureCreated(ID3D11Device* device)
    {
        if (_buffer != null) return true;
        if (device == null) return false;

        if (!TryCreateStructuredBuffer(device, SpanBytes, out _buffer, out _shaderResourceView))
            return false;

        if (!TryCreateStructuredBuffer(device, sizeof(uint), out _slotBuffer, out _slotShaderResourceView)
         || !TryCreateStructuredBuffer(device, SpanBytes, out _scalarBuffer, out _scalarShaderResourceView))
        {
            Release();
            return false;
        }

        return true;
    }

    public void UpdateSlots(ID3D11DeviceContext* deviceContext, int* slots, uint count)
    {
        if (_slotBuffer == null || count == 0) return;

        var box = new D3D11_BOX
        {
            left = 0, right = count * sizeof(uint),
            top  = 0, bottom = 1,
            front = 0, back = 1,
        };

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext).fnptr!(
            deviceContext, (ID3D11Resource*)_slotBuffer, 0, &box, slots, 0, 0);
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

    public void Capture(ID3D11DeviceContext* deviceContext, uint slot, ID3D11Buffer* source, uint sourceOffset) =>
        Copy(deviceContext, _buffer, slot, source, sourceOffset, SpanBytes);

    public void CaptureScalarBlock(
        ID3D11DeviceContext* deviceContext, uint slot, ID3D11Buffer* source, uint blockOffset) =>
        Copy(deviceContext, _scalarBuffer, slot, source, blockOffset, SpanBytes);

    private void Copy(
        ID3D11DeviceContext* deviceContext, ID3D11Buffer* destination, uint slot,
        ID3D11Buffer* source, uint sourceOffset, uint bytes)
    {
        if (destination == null || source == null || slot >= _slotCount) return;

        var sourceBox = new D3D11_BOX
        {
            left = sourceOffset, right = sourceOffset + bytes,
            top  = 0, bottom = 1,
            front = 0, back = 1,
        };

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext).fnptr!(
            deviceContext,
            (ID3D11Resource*)destination, 0, slot * SpanBytes, 0, 0,
            (ID3D11Resource*)source, 0, &sourceBox);
    }

    public void Release()
    {
        if (_shaderResourceView != 0) FfxD3D11Calls.ComRelease(_shaderResourceView).fnptr!(_shaderResourceView);
        if (_buffer != null) FfxD3D11Calls.ComRelease((nint)_buffer).fnptr!((nint)_buffer);
        if (_slotShaderResourceView != 0) FfxD3D11Calls.ComRelease(_slotShaderResourceView).fnptr!(_slotShaderResourceView);
        if (_slotBuffer != null) FfxD3D11Calls.ComRelease((nint)_slotBuffer).fnptr!((nint)_slotBuffer);
        if (_scalarShaderResourceView != 0) FfxD3D11Calls.ComRelease(_scalarShaderResourceView).fnptr!(_scalarShaderResourceView);
        if (_scalarBuffer != null) FfxD3D11Calls.ComRelease((nint)_scalarBuffer).fnptr!((nint)_scalarBuffer);

        _shaderResourceView = 0;
        _buffer = null;
        _slotShaderResourceView = 0;
        _slotBuffer = null;
        _scalarShaderResourceView = 0;
        _scalarBuffer = null;
    }
}
