using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: The single 32-byte layout every captured draw is normalised to. Attribute sources established
// from raw stream-output bytes: TEXCOORD1.xyz = world position, TEXCOORD0 = UV, COLOR0.rgb =
// per-vertex shading term; no FFX shader declares a NORMAL semantic.
internal static class CanonicalVertex
{
    public const uint StrideBytes = 32;

    public const uint PositionComponents = 3;
    public const uint UvComponents       = 2;
    public const uint ColorComponents    = 3;

    public const string UvSemantic            = "TEXCOORD";
    public const uint   UvSemanticIndex       = 0;

    // Bot: Effect shaders emit no world position - SV_POSITION is the only position there is, and it is
    // a system value stream-output never receives, so the capture shaders republish it as a TEXCOORD,
    // at the index their profile names. Clip w rides in the colour slot, costing these draws their
    // vertex colour.
    public const string ClipPositionSemantic = "TEXCOORD";

    // Bot: Its own register, not the clip position's .w: naming one semantic twice in a stream-output
    // declaration silently delivers only one of the entries.
    public const string ClipWSemantic = "TEXCOORD";
}

internal sealed class SoCaptureLayout
{
    public required nint GeometryShader { get; init; }
}

// Bot: One capture geometry shader and the vertex-shader output signature it links behind. D3D
// matches these stages by semantic, so a family naming its tint COLOR0 needs its own.
internal sealed record CaptureProfile
{
    public required string ResourceName { get; init; }
    public required (uint Register, string Semantic, uint Index, uint Components)[] Expected { get; init; }

    // Bot: The TEXCOORD indices the capture shader republishes clip xyz and clip w under.
    public uint ClipPositionIndex { get; init; } = 3;
    public uint ClipWIndex        { get; init; } = 4;
}

// Bot: One stream-output pseudo-GS per vertex shader, normalising its output to CanonicalVertex with
// gap entries for missing attributes; shaders with no position interpolant are negative-cached.
internal sealed unsafe class SoGeometryShaderCache
{
    private const uint RasterizedStreamNormalRender = 0;

    // Bot: First match wins, and a profile ignores outputs it does not list, so the screen-UV family
    // comes before the plain effect family it is a superset of.
    private static readonly CaptureProfile[] Profiles =
    [
        new CaptureProfile
        {
            ResourceName = "EffectScreenUvCapture.cso",
            Expected = [ (0u, "SV_POSITION", 0u, 4u), (1u, "TEXCOORD", 1u, 4u),
                         (2u, "TEXCOORD", 0u, 2u),    (2u, "TEXCOORD", 3u, 2u),
                         (3u, "TEXCOORD", 2u, 3u) ],
            ClipPositionIndex = 4,
            ClipWIndex        = 5,
        },
        new CaptureProfile
        {
            ResourceName = "EffectCapture.cso",
            Expected = [ (0u, "SV_POSITION", 0u, 4u), (1u, "TEXCOORD", 1u, 4u),
                         (2u, "TEXCOORD", 0u, 2u),    (3u, "TEXCOORD", 2u, 3u) ],
        },
        new CaptureProfile
        {
            ResourceName = "BrokenScreenCapture.cso",
            Expected = [ (0u, "SV_POSITION", 0u, 4u), (1u, "COLOR", 0u, 4u), (2u, "TEXCOORD", 0u, 2u) ],
        },
    ];

    private readonly HashSet<nint> _warnedSignatures = new();

    private readonly FhLogger _logger;
    private readonly Dictionary<nint, SoCaptureLayout?> _layoutByVertexShader = new();

    private readonly Dictionary<string, nint> _sharedByResource = new();

    private readonly HashSet<nint> _createdGeometryShaders = new();

    public SoGeometryShaderCache(FhLogger logger) => _logger = logger;

    public bool IsOwnGeometryShader(nint geometryShader) => _createdGeometryShaders.Contains(geometryShader);

    public bool TryGetOrCreate(
        ID3D11Device* device, nint vertexShader, byte[] bytecode, out SoCaptureLayout layout)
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

        return CreateClipSpaceLayout(device, vertexShader, signature);
    }

    private SoCaptureLayout? CreateClipSpaceLayout(
        ID3D11Device* device, nint vertexShader, List<DxbcOutputElement> vertexSignature)
    {
        CaptureProfile? profile = FindProfile(vertexSignature);
        if (profile == null)
        {
            if (_warnedSignatures.Add(vertexShader))
                _logger.Warning(
                    $"[so-cache] VS 0x{vertexShader:X8}: outputs do not sit in the registers any " +
                    $"capture shader was compiled against; it is not captured.");
            return null;
        }

        string resourceName = profile.ResourceName;

        if (!_sharedByResource.TryGetValue(resourceName, out nint sharedShader))
        {
            byte[]? gs = LoadCaptureShader(resourceName);
            if (gs == null) return null;

            // Bot: Read the GS's own signature rather than assuming where its outputs sit: fxc packs
            // them, so a hardcoded StartComponent of 0 silently captures the wrong bytes.
            if (!DxbcOutputSignature.TryParse(gs, out List<DxbcOutputElement> gsSignature, out string gsFailure))
            {
                _logger.Warning($"[so-cache] {resourceName}: {gsFailure}");
                return null;
            }

            DxbcOutputElement? clip = FindElement(
                gsSignature, CanonicalVertex.ClipPositionSemantic, profile.ClipPositionIndex,
                CanonicalVertex.PositionComponents);
            DxbcOutputElement? uv = FindElement(
                gsSignature, CanonicalVertex.UvSemantic, CanonicalVertex.UvSemanticIndex,
                CanonicalVertex.UvComponents);
            DxbcOutputElement? clipW = FindElement(
                gsSignature, CanonicalVertex.ClipWSemantic, profile.ClipWIndex, 1);

            if (clip == null || uv == null || clipW == null)
            {
                _logger.Warning($"[so-cache] {resourceName} does not expose the expected capture outputs");
                return null;
            }

            sharedShader = CreateStreamOutShader(device, gs, clip, uv, clipW);
            if (sharedShader == 0) return null;

            _createdGeometryShaders.Add(sharedShader);
            _sharedByResource[resourceName] = sharedShader;
            _logger.Warning($"[so-cache] {resourceName} bound behind VS 0x{vertexShader:X8}");
        }

        return new SoCaptureLayout { GeometryShader = sharedShader };
    }

    // Bot: By register, not by semantic - a mismatched order delivers the wrong attribute silently.
    private static CaptureProfile? FindProfile(List<DxbcOutputElement> signature)
    {
        foreach (CaptureProfile profile in Profiles)
        {
            if (Matches(signature, profile)) return profile;
        }
        return null;
    }

    private static bool Matches(List<DxbcOutputElement> signature, CaptureProfile profile)
    {
        foreach ((uint register, string semantic, uint index, uint components) in profile.Expected)
        {
            DxbcOutputElement? element = FindElement(signature, semantic, index, components);
            if (element == null || element.Register != register) return false;
        }

        return true;
    }

    private byte[]? LoadCaptureShader(string resourceName)
    {
        using Stream? stream = Assembly.GetExecutingAssembly()
            .GetManifestResourceStream(resourceName);
        if (stream == null)
        {
            _logger.Warning($"[so-cache] Embedded '{resourceName}' is missing from the assembly");
            return null;
        }

        using var memory = new MemoryStream();
        stream.CopyTo(memory);
        return memory.ToArray();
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
