using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: The realized store's keys: "4007" is model 0x4007's 'FXSK' with geometry, "4007.tex" its 'FXLK' looks.
internal static class RealizedStoreKeys
{
    public const string LooksSuffix = ".tex";

    public static string Geometry(ushort modelId) => $"{modelId:X4}";
    public static string Looks(ushort modelId)    => Geometry(modelId) + LooksSuffix;
}

// Bot: Mirrors each model UE5 asks to realize into the realized store, read by the plugin's FFXRealizedModelMirror.h:
// its geometry once, and its looks whenever FFX draws it differently.
internal sealed unsafe class RealizedModelMirror
{
    public const string StoreName = "FFX_UE5_RealizedModels";

    private readonly FhLogger                  _logger;
    private readonly MirrorStore               _store = new(StoreName);
    private readonly RealizationRequestChannel _requests = new();
    private readonly RealizedGeometryMirror    _geometry;
    private readonly RealizedLookCapture       _looks;

    private readonly List<ushort> _changed = new();

    public RealizedModelMirror(FhLogger logger, PipelineStateShadow pipeline, BoundPixelConstants constants,
                               SceneMaterialParameters materialParameters, ChrTextureAnimationCapture textureAnimation,
                               SceneMaterialProbe materialProbe, SceneTextureShare textureShare)
    {
        _logger   = logger;
        _geometry = new RealizedGeometryMirror(logger, _store);
        _looks    = new RealizedLookCapture(_geometry, pipeline, constants, materialParameters, textureAnimation, materialProbe, textureShare);
    }

    public void Open()
    {
        _store.Open(_logger);
        _requests.Open(_logger);
    }

    public void OnPlatformBound(nint device) => _geometry.OnPlatformBound(device);

    // Bot: Game thread.
    public void Sync()
    {
        if (!_store.IsOpen) return;

        _requests.Refresh();

        _changed.Clear();
        _geometry.Sync(_requests.Requested, _changed);
        foreach (ushort modelId in _changed)
        {
            _looks.Forget(modelId);
            if (!_geometry.IsPublished(modelId)) _store.Withdraw(RealizedStoreKeys.Looks(modelId));
        }

        _looks.Publish(_store);
        _store.Commit();
    }

    // Bot: Draw thread, before FFX's draw.
    public void OnDraw(ID3D11DeviceContext* deviceContext, ID3D11Device* device, nint segment, nint pixelShader)
    {
        _geometry.OnDraw((nint)deviceContext);
        _looks.OnDraw(deviceContext, device, segment, pixelShader);
    }
}
