using System.Collections.Generic;

namespace FfxUe5;

// Bot: The layer each call made by FFX's frame recorder (FUN_00668930) draws, by the callee's RVA; any other call
// draws the scene or a screen filter. Traced live per call site; see docs/bot/ffx-frame-layers.md.
internal static class RecorderCalls
{
    private static readonly Dictionary<nint, FrameLayerKind> KindByCallee = new()
    {
        [0x253960] = FrameLayerKind.Movie,      // FUN_00653960
        [0x250CB0] = FrameLayerKind.Interface,  // FUN_00650cb0: menus, HUD, dialogue, subtitles
        [0x2E7F00] = FrameLayerKind.Interface,  // FUN_006e7f00: movie skip prompt
        [0x6267F0] = FrameLayerKind.Interface,  // FUN_00a267f0: field minimap
        [0x292C40] = FrameLayerKind.None,       // FUN_00692c40
        [0x1BC060] = FrameLayerKind.None,       // FUN_005bc060
        [0x250340] = FrameLayerKind.Interface,  // FUN_00650340: field minimap's route, scissored to its panel
        [0x2AE450] = FrameLayerKind.None,       // FUN_006ae450: fade runner; its quads are FadeQuadDraw's
        [0x252A10] = FrameLayerKind.Interface,  // FUN_00652a10: sphere grid, its meshes and text
        [0x2D5680] = FrameLayerKind.Transition, // FUN_006d5680: battle swirl glass (Brokenscreen)
        [0x2D4E20] = FrameLayerKind.Snapshot,   // FUN_006d4e20: battle swirl's capture of the frame it breaks
        [0x295440] = FrameLayerKind.None,       // FUN_00695440: the brightness setting, forced neutral; UE5 owns brightness
        [0x2531B0] = FrameLayerKind.Distortion, // FUN_006531b0: DttSpecial effects over the frame held in rt+0xa8
        [0x250670] = FrameLayerKind.Transparent, // FUN_00650670: the transparent pass
    };

    public static FrameLayerKind KindOf(nint calleeRva) =>
        KindByCallee.TryGetValue(calleeRva, out FrameLayerKind kind) ? kind : FrameLayerKind.Scene;
}
