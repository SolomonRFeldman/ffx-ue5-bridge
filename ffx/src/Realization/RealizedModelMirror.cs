using System.Collections.Generic;
using System.Collections.Immutable;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: The channel ffx.realized-models, which the plugin's UFFXRealizationSubsystem sets: the models UE5 realizes.
internal readonly record struct RealizationRequests(ushort[] ModelIds);

// Bot: Keys of the stores ffx.realized-geometry and ffx.realized-looks: 4007 is model 0x4007.
internal static class RealizedStoreKeys
{
    public static string Of(ushort modelId) => $"{modelId:X4}";
}

// Bot: Mirrors each model UE5 asks to realize for the plugin's FFXRealizationSubsystem.h: its geometry once, and its looks
// whenever FFX draws it differently.
internal sealed unsafe class RealizedModelMirror
{
    private readonly StateReceiver<RealizationRequests> _requests = Ue5Channels.ReceiveState<RealizationRequests>("ffx.realized-models");
    private readonly RealizedGeometryMirror _geometry;
    private readonly RealizedLookCapture    _looks;

    private readonly List<ushort> _changed = new();
    private ImmutableHashSet<ushort> _requested = [];

    public RealizedModelMirror(FhLogger logger, PipelineStateShadow pipeline, BoundPixelConstants constants,
                               SceneMaterialParameters materialParameters, ChrTextureAnimationCapture textureAnimation,
                               SceneMaterialProbe materialProbe, SceneTextureShare textureShare)
    {
        _geometry = new RealizedGeometryMirror(logger);
        _looks    = new RealizedLookCapture(_geometry, pipeline, constants, materialParameters, textureAnimation, materialProbe, textureShare);
        _requests.Changed += () => _requested = _requests.TryGet(out RealizationRequests requests) ? [.. requests.ModelIds] : [];
    }

    public void OnPlatformBound(nint device) => _geometry.OnPlatformBound(device);

    // Bot: Game thread.
    public void Sync()
    {
        _changed.Clear();
        _geometry.Sync(_requested, _changed);
        foreach (ushort modelId in _changed) _looks.Forget(modelId);

        _looks.Publish();
    }

    // Bot: Draw thread, before FFX's draw.
    public void OnDraw(ID3D11DeviceContext* deviceContext, ID3D11Device* device, nint segment, nint pixelShader)
    {
        _geometry.OnDraw((nint)deviceContext);
        _looks.OnDraw(deviceContext, device, segment, pixelShader);
    }
}
