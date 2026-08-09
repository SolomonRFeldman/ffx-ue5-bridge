using System.Collections.Generic;

using Fahrenheit.Events;

namespace FfxUe5;

// Where each pixel shader keeps its material parameters inside cb0, read from the shader's own
// reflection data at creation.
internal sealed class SceneMaterialParameters
{
    private const string GlobalsBufferName = "$Globals";
    private const string MaterialColourName = "MaterialColour";

    private const int NotPresent = -1;

    private readonly Dictionary<nint, int> _materialColourOffsetByPixelShader = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        _materialColourOffsetByPixelShader[e.PixelShader] =
            DxbcConstantBuffer.TryFindVariableOffset(
                e.Bytecode, GlobalsBufferName, MaterialColourName, out uint offset)
                ? (int)offset
                : NotPresent;
    }

    public bool TryGetMaterialColourOffset(nint pixelShader, out uint byteOffset)
    {
        byteOffset = 0;

        if (!_materialColourOffsetByPixelShader.TryGetValue(pixelShader, out int offset) || offset == NotPresent)
            return false;

        byteOffset = (uint)offset;
        return true;
    }
}
