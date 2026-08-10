using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Whether a draw the game just issued is one of the 2D layers the mirror replays, and which of FFX's
// two UI renderers issued it.
internal sealed unsafe class UiDrawFilter
{
    // Only mains whose own name is unambiguous about being interface; a wider list sweeps in
    // full-screen effects that merely draw over the frame.
    private static readonly HashSet<FfxMainShader> MenuMains =
    [
        FfxMainShader.Text,
        FfxMainShader.Optimizedfont,
        FfxMainShader.Menudefault,
        FfxMainShader.Menudefaultshaderna,
        FfxMainShader.Menudefaultshadernb,
        FfxMainShader.Menudefaultshadernt,
        FfxMainShader.Menudefaultshaderntnb,
        FfxMainShader.Menudefaultshaderntztest,
        FfxMainShader.Pausemenu,
    ];

    private readonly TextureAssetPaths _assetPaths;
    private readonly MainShaderResolver _mains = new();

    public UiDrawFilter(FhLogger logger) => _assetPaths = new TextureAssetPaths(logger);

    public void Install(FhModule owner) => _assetPaths.Install(owner);

    public void OnTextureCreated(TextureCreatedEventArgs e) => _assetPaths.OnTextureCreated(e);

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e) => _mains.OnPixelShaderCreated(e);

    public bool ShouldMirror(ID3D11DeviceContext* deviceContext, nint pixelShader, out IggyDraw iggy)
    {
        iggy = IggyDrawProbe.Classify(deviceContext);

        // An intermediate is a half-built surface at its own coordinates; the composite that samples
        // it is a main-target draw and arrives on its own.
        if (iggy == IggyDraw.Offscreen) return false;
        if (iggy == IggyDraw.MainTarget) return true;

        string?[] boundAssets = _assetPaths.BoundAssets(deviceContext, out bool anyTextureBound);
        FfxMainShader main = _mains.Resolve(pixelShader);

        // A draw sampling interface art is UI whatever drew it. The shader name reaches glyphs,
        // which carry no nameable texture at all.
        if (SamplesUiArt(boundAssets)) return true;
        if (MenuMains.Contains(main)) return true;

        // FFX's UI shaders are the blobs the table drops or compiles into the exe, so a shader that
        // does resolve - ChrLit, Brokenscreen - is known to be something else.
        return !anyTextureBound && main == FfxMainShader.Unknown && !DrawDepthState.TestsDepth(deviceContext);
    }

    private static bool SamplesUiArt(string?[] boundAssets)
    {
        foreach (string? asset in boundAssets)
            if (asset != null && FfxAssetPath.IsUiArt(asset)) return true;

        return false;
    }
}
