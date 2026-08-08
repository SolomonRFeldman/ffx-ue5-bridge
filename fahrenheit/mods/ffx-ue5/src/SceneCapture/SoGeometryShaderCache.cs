using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// The single 32-byte layout every captured draw is normalised to. Attribute sources established
// from raw stream-output bytes: TEXCOORD1.xyz = world position, TEXCOORD0 = UV, COLOR0.rgb =
// per-vertex shading term; no FFX shader declares a NORMAL semantic.
internal static class CanonicalVertex
{
    public const uint StrideBytes = 32;

    public const uint PositionComponents = 3;
    public const uint UvComponents       = 2;
    public const uint ColorComponents    = 3;

    public const string PositionSemantic      = "TEXCOORD";
    public const uint   PositionSemanticIndex = 1;
    public const string UvSemantic            = "TEXCOORD";
    public const uint   UvSemanticIndex       = 0;
    public const string ColorSemantic         = "COLOR";
    public const uint   ColorSemanticIndex    = 0;
}

internal sealed class SoCaptureLayout
{
    public required nint GeometryShader { get; init; }
    public required bool HasColor       { get; init; }
}

// One stream-output pseudo-GS per vertex shader, normalising its output to CanonicalVertex with
// gap entries for missing attributes; shaders with no position interpolant are negative-cached.
internal sealed unsafe class SoGeometryShaderCache
{
    private const uint RasterizedStreamNormalRender = 0;

    private readonly FhLogger _logger;
    private readonly Dictionary<nint, SoCaptureLayout?> _layoutByVertexShader = new();

    private readonly HashSet<nint> _createdGeometryShaders = new();

    public SoGeometryShaderCache(FhLogger logger) => _logger = logger;

    public bool IsOwnGeometryShader(nint geometryShader) => _createdGeometryShaders.Contains(geometryShader);

    public bool TryGetOrCreate(ID3D11Device* device, nint vertexShader, byte[] bytecode, out SoCaptureLayout layout)
    {
        layout = null!;
        if (vertexShader == 0 || device == null) return false;

        if (_layoutByVertexShader.TryGetValue(vertexShader, out SoCaptureLayout? cached))
        {
            if (cached == null) return false;
            layout = cached;
            return true;
        }

        SoCaptureLayout? created = Create(device, vertexShader, bytecode);
        _layoutByVertexShader[vertexShader] = created;
        if (created == null) return false;

        layout = created;
        return true;
    }

    private SoCaptureLayout? Create(ID3D11Device* device, nint vertexShader, byte[] bytecode)
    {
        if (bytecode == null || bytecode.Length == 0)
        {
            _logger.Warning($"[so-cache] VS 0x{vertexShader:X8}: no bytecode recorded at creation time");
            return null;
        }

        if (!DxbcOutputSignature.TryParse(bytecode, out List<DxbcOutputElement> signature, out string parseFailure))
        {
            _logger.Warning($"[so-cache] VS 0x{vertexShader:X8}: {parseFailure}");
            return null;
        }

        LogSignature(vertexShader, signature);

        DxbcOutputElement? position = FindElement(
            signature, CanonicalVertex.PositionSemantic, CanonicalVertex.PositionSemanticIndex,
            CanonicalVertex.PositionComponents);

        if (position == null)
        {
            return null;
        }

        DxbcOutputElement? uv = FindElement(
            signature, CanonicalVertex.UvSemantic, CanonicalVertex.UvSemanticIndex, CanonicalVertex.UvComponents);

        DxbcOutputElement? color = FindElement(
            signature, CanonicalVertex.ColorSemantic, CanonicalVertex.ColorSemanticIndex,
            CanonicalVertex.ColorComponents);

        nint geometryShader = CreateStreamOutShader(device, bytecode, position, uv, color);
        if (geometryShader == 0) return null;

        _createdGeometryShaders.Add(geometryShader);

        return new SoCaptureLayout
        {
            GeometryShader = geometryShader,
            HasColor       = color != null,
        };
    }

    private void LogSignature(nint vertexShader, List<DxbcOutputElement> signature)
    {
        var described = new System.Text.StringBuilder();
        foreach (DxbcOutputElement element in signature)
        {
            if (described.Length > 0) described.Append(' ');
            described.Append(element.SemanticName).Append(element.SemanticIndex)
                     .Append('(').Append("xyzw".Substring(element.StartComponent, element.ComponentCount)).Append(')');
        }
        _logger.Info($"[so-cache] VS 0x{vertexShader:X8} outputs: {described}");
    }

    private nint CreateStreamOutShader(
        ID3D11Device* device,
        byte[] bytecode,
        DxbcOutputElement position,
        DxbcOutputElement? uv,
        DxbcOutputElement? color)
    {
        var entries = new List<FfxD3D11Calls.FfxSoDeclarationEntry>(6);
        var allocatedNames = new List<nint>(3);

        try
        {
            AppendSlot(entries, allocatedNames, position, CanonicalVertex.PositionComponents);
            AppendSlot(entries, allocatedNames, uv,       CanonicalVertex.UvComponents);
            AppendSlot(entries, allocatedNames, color,    CanonicalVertex.ColorComponents);

            uint bufferStride = CanonicalVertex.StrideBytes;
            nint geometryShader = 0;

            FfxD3D11Calls.FfxSoDeclarationEntry[] entryArray = entries.ToArray();
            fixed (byte* bytecodePtr = bytecode)
            fixed (FfxD3D11Calls.FfxSoDeclarationEntry* entryPtr = entryArray)
            {
                HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateGeometryShaderWithStreamOutput(device)
                    .fnptr!(device, bytecodePtr, (nuint)bytecode.Length, entryPtr, (uint)entryArray.Length,
                            &bufferStride, 1, RasterizedStreamNormalRender, 0, &geometryShader);

                if (hr != HRESULT.S_OK || geometryShader == 0)
                {
                    _logger.Warning(
                        $"[so-cache] CreateGeometryShaderWithStreamOutput failed: 0x{(uint)hr:X8} " +
                        $"({entryArray.Length} entries, stride {bufferStride}B)");
                    return 0;
                }
            }

            return geometryShader;
        }
        finally
        {
            foreach (nint ptr in allocatedNames)
                if (ptr != 0) Marshal.FreeHGlobal(ptr);
        }
    }

    private static void AppendSlot(
        List<FfxD3D11Calls.FfxSoDeclarationEntry> entries,
        List<nint> allocatedNames,
        DxbcOutputElement? element,
        uint desiredComponents)
    {
        uint written = 0;

        if (element != null)
        {
            written = Math.Min(desiredComponents, element.ComponentCount);
            nint namePtr = Marshal.StringToHGlobalAnsi(element.SemanticName);
            allocatedNames.Add(namePtr);

            entries.Add(new FfxD3D11Calls.FfxSoDeclarationEntry
            {
                Stream         = 0,
                SemanticName   = (byte*)namePtr,
                SemanticIndex  = element.SemanticIndex,
                StartComponent = element.StartComponent,
                ComponentCount = (byte)written,
                OutputSlot     = 0,
            });
        }

        uint padding = desiredComponents - written;
        if (padding == 0) return;

        entries.Add(new FfxD3D11Calls.FfxSoDeclarationEntry
        {
            Stream         = 0,
            SemanticName   = null, // gap: skip this many components in the output record
            SemanticIndex  = 0,
            StartComponent = 0,
            ComponentCount = (byte)padding,
            OutputSlot     = 0,
        });
    }

    private static DxbcOutputElement? FindElement(
        List<DxbcOutputElement> signature, string semanticName, uint semanticIndex, uint minimumComponents)
    {
        foreach (DxbcOutputElement element in signature)
        {
            if (element.SemanticIndex != semanticIndex) continue;
            if (element.ComponentCount < minimumComponents) continue;
            if (string.Equals(element.SemanticName, semanticName, StringComparison.OrdinalIgnoreCase))
                return element;
        }
        return null;
    }
}
