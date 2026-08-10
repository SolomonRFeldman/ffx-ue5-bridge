using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// The file each texture was loaded from, and the ones a draw currently samples. FFX opens a
// texture's file immediately before creating it, so the file being read when a texture appears names
// that texture.
internal sealed unsafe class TextureAssetPaths
{
    // Phyre::PSerialization::PStreamFile's constructor, which every file open passes through.
    // __thiscall over five stack arguments, taking the path as its second parameter.
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate nint d_StreamFileCtor(nint self, nint path, bool readOnly, uint p3, uint p4, bool p5);

    private static FhMethodHandle<d_StreamFileCtor> StreamFileCtor
        => new(new FhMethodLocation("FFX.exe", 0x207D80));

    // FUN_006A3CA0 binds up to four textures per element - TextureSampler, TextureSamplerState,
    // TargetTexture, CCTexture - and sets CCTexture first on one path, so an element's own art is not
    // reliably in slot 0.
    private const uint SampledSlotCount = 8;

    // Stamped onto the texture rather than kept against its address: D3D reuses addresses once a
    // texture is released, and a scene render target inheriting a menu asset's path reads as UI.
    private static readonly Guid AssetPathStamp = new("6E1C4B2A-1F44-4D63-9E70-2B8A5C3D7F10");

    private readonly FhLogger _logger;
    private readonly List<string> _paths = new();

    private string? _lastOpenedPath;

    public TextureAssetPaths(FhLogger logger) => _logger = logger;

    public void Install(FhModule owner)
    {
        if (!StreamFileCtor.hook(owner, h_stream_file_ctor))
            _logger.Warning("[ui-assets] Failed to hook the file open; asset names unavailable.");
    }

    // The path is taken rather than read, because it names one texture: leaving it standing would go
    // on naming every texture created afterwards, render targets included. Normalised here rather
    // than per draw, because it never changes once stamped.
    public void OnTextureCreated(TextureCreatedEventArgs e)
    {
        string? path = _lastOpenedPath;
        _lastOpenedPath = null;

        if (path == null || !FfxAssetPath.IsTexture(path)) return;

        int index = _paths.Count;
        _paths.Add(FfxAssetPath.Normalise(path));

        Guid stamp = AssetPathStamp;
        FfxD3D11Calls.D3D11_ID3D11DeviceChild_SetPrivateData(e.Texture)
            .fnptr!(e.Texture, &stamp, sizeof(int), &index);
    }

    // A null name means either nothing is bound in that slot or the texture was never named, which
    // are different things - anyTextureBound separates them.
    public string?[] BoundAssets(ID3D11DeviceContext* deviceContext, out bool anyTextureBound)
    {
        nint* views = stackalloc nint[(int)SampledSlotCount];
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetShaderResources(deviceContext)
            .fnptr!(deviceContext, 0, SampledSlotCount, views);

        anyTextureBound = false;
        var names = new string?[SampledSlotCount];
        for (int slot = 0; slot < SampledSlotCount; slot++)
        {
            anyTextureBound |= views[slot] != 0;
            names[slot] = PathOf(views[slot]);
            ReleaseIfSet(views[slot]);
        }
        return names;
    }

    private string? PathOf(nint view)
    {
        if (view == 0) return null;

        nint resource = 0;
        FfxD3D11Calls.D3D11_ID3D11View_GetResource(view).fnptr!(view, &resource);
        if (resource == 0) return null;

        try
        {
            Guid stamp = AssetPathStamp;
            int index = 0;
            uint size = sizeof(int);

            if (FfxD3D11Calls.D3D11_ID3D11DeviceChild_GetPrivateData(resource)
                    .fnptr!(resource, &stamp, &size, &index) != HRESULT.S_OK
             || size != sizeof(int) || (uint)index >= (uint)_paths.Count) return null;

            return _paths[index];
        }
        finally { ReleaseIfSet(resource); }
    }

    private static void ReleaseIfSet(nint comObject)
    {
        if (comObject != 0) FfxD3D11Calls.ComRelease(comObject).fnptr!(comObject);
    }

    private nint h_stream_file_ctor(nint self, nint path, bool readOnly, uint p3, uint p4, bool p5)
    {
        if (path != 0) _lastOpenedPath = Marshal.PtrToStringAnsi(path);

        return StreamFileCtor.chain_from(h_stream_file_ctor).fnptr!(self, path, readOnly, p3, p4, p5);
    }
}
