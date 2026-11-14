using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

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

    // Which layer the last mirrored draw belonged to.
    public bool OverFade { get; private set; }

    // Bot: Fahrenheit's ImGui overlay draws after FFX's frame, before Present; all of it is interface, wherever its
    // textures come from. It draws over the fade without becoming the layer FFX's next unnamed draws inherit.
    private bool _inImGuiOverlay;
    private bool _overFadeBeforeImGui;

    public UiDrawFilter(FhLogger logger) => _assetPaths = new TextureAssetPaths(logger);

    public void Install(FhModule owner) => _assetPaths.Install(owner);

    public void OnTextureCreated(TextureCreatedEventArgs e) => _assetPaths.OnTextureCreated(e);

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e) => _mains.OnPixelShaderCreated(e);

    public void BeginImGuiOverlay()
    {
        _overFadeBeforeImGui = OverFade;
        _inImGuiOverlay      = true;
    }

    public void EndImGuiOverlay()
    {
        if (!_inImGuiOverlay) return;

        _inImGuiOverlay = false;
        OverFade        = _overFadeBeforeImGui;
    }

    public bool ShouldMirror(ID3D11DeviceContext* deviceContext, nint pixelShader)
    {
        if (_inImGuiOverlay)
        {
            OverFade = true;
            return true;
        }

        IggyDraw iggy = IggyDrawProbe.Classify(deviceContext);

        // An intermediate is a half-built surface at its own coordinates; the composite that samples
        // it is a main-target draw and arrives on its own.
        if (iggy == IggyDraw.Offscreen) return false;

        if (iggy == IggyDraw.MainTarget)
        {
            OverFade = true;
            return true;
        }

        string?[] boundAssets = _assetPaths.BoundAssets(deviceContext, out bool anyTextureBound);
        FfxMainShader main = _mains.Resolve(pixelShader);

        // A draw sampling interface art is UI whatever drew it. The shader name reaches glyphs,
        // which carry no nameable texture at all.
        bool mirror = SamplesUiArt(boundAssets) || MenuMains.Contains(main)
                   || (main == FfxMainShader.Prerendered && FfxUiRooms.UiScreenActive);

        // FFX's UI shaders are the blobs the table drops or compiles into the exe, so a shader that
        // does resolve - ChrLit, Brokenscreen - is known to be something else.
        mirror = mirror || (!anyTextureBound && main == FfxMainShader.Unknown && !DrawDepthState.TestsDepth(deviceContext));

        if (mirror) OverFade = DrawsOverFade(boundAssets);

        return mirror;
    }

    // Exp menu draws over fade.
    private bool DrawsOverFade(string?[] boundAssets)
    {
        foreach (string? asset in boundAssets)
        {
            if (asset == null) continue;
            if (asset.Contains("/base_ftc/")) continue;
            if (asset.Contains("/menu/titl/")) return false;

            return asset.Contains("/menu/") || asset.Contains("/menu_us/");
        }

        return OverFade;
    }

    private static bool SamplesUiArt(string?[] boundAssets)
    {
        foreach (string? asset in boundAssets)
            if (asset != null && FfxAssetPath.IsUiArt(asset)) return true;

        return false;
    }
}
