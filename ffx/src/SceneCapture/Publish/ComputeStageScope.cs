using System;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Captures the compute stage of a device context we are borrowing mid-frame, and puts it back on
// Dispose. Without this the game's next compute dispatch inherits whatever we bound, and every
// CSGet* reference we took leaks a COM reference per frame.
internal unsafe ref struct ComputeStageScope
{
    private const uint ConstantBufferSlots = 2;

    private readonly ID3D11DeviceContext* _deviceContext;

    private nint _shader;
    private uint _classInstanceCount;
    private nint _shaderResourceView;
    private nint _unorderedAccessView;
    private nint _constantBuffer0;
    private nint _constantBuffer1;

    private ComputeStageScope(ID3D11DeviceContext* deviceContext)
    {
        _deviceContext = deviceContext;

        nint shader = 0;
        uint classInstanceCount = 0;
        nint shaderResourceView = 0;
        nint unorderedAccessView = 0;
        nint* constantBuffers = stackalloc nint[(int)ConstantBufferSlots];

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSGetShader(deviceContext)
            .fnptr!(deviceContext, &shader, 0, &classInstanceCount);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSGetShaderResources(deviceContext)
            .fnptr!(deviceContext, 0, 1, &shaderResourceView);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSGetUnorderedAccessViews(deviceContext)
            .fnptr!(deviceContext, 0, 1, &unorderedAccessView);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSGetConstantBuffers(deviceContext)
            .fnptr!(deviceContext, 0, ConstantBufferSlots, constantBuffers);

        _shader              = shader;
        _classInstanceCount  = classInstanceCount;
        _shaderResourceView  = shaderResourceView;
        _unorderedAccessView = unorderedAccessView;
        _constantBuffer0     = constantBuffers[0];
        _constantBuffer1     = constantBuffers[1];
    }

    public static ComputeStageScope Capture(ID3D11DeviceContext* deviceContext) => new(deviceContext);

    public void Dispose()
    {
        uint uavInitialCount = 0;
        nint shaderResourceView = _shaderResourceView;
        nint unorderedAccessView = _unorderedAccessView;
        nint* constantBuffers = stackalloc nint[(int)ConstantBufferSlots];
        constantBuffers[0] = _constantBuffer0;
        constantBuffers[1] = _constantBuffer1;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShader(_deviceContext)
            .fnptr!(_deviceContext, _shader, 0, _classInstanceCount);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShaderResources(_deviceContext)
            .fnptr!(_deviceContext, 0, 1, &shaderResourceView);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews(_deviceContext)
            .fnptr!(_deviceContext, 0, 1, &unorderedAccessView, &uavInitialCount);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetConstantBuffers(_deviceContext)
            .fnptr!(_deviceContext, 0, ConstantBufferSlots, constantBuffers);

        ReleaseIfSet(_shader);
        ReleaseIfSet(_shaderResourceView);
        ReleaseIfSet(_unorderedAccessView);
        ReleaseIfSet(_constantBuffer0);
        ReleaseIfSet(_constantBuffer1);
    }

    private static void ReleaseIfSet(nint comObject)
    {
        if (comObject != 0) FfxD3D11Calls.ComRelease(comObject).fnptr!(comObject);
    }
}
