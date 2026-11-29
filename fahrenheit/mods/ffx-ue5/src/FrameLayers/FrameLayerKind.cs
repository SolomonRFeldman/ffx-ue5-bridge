namespace FfxUe5;

// Bot: What a run of FFX's draws is, in FFX's own frame order. Values cross to UE5 (EFFXFrameLayerKind).
internal enum FrameLayerKind : byte
{
    // Bot: Target setup between layers; draws nothing a layer owns.
    None      = 0,
    Scene     = 1,
    Movie     = 2,
    Fade      = 3,
    Interface = 4,
    // Bot: Drawn after FFX's frame recorder: Iggy's menus and Fahrenheit's ImGui.
    Overlay   = 5,
    // Bot: The battle swirl's glass, drawn over the fade that paints the arena out.
    Transition = 6,
    // Bot: The battle swirl's snapshot of the frame its glass breaks (FUN_006d4e20), taken once as the swirl starts.
    Snapshot   = 7,
    // Bot: Blendframe (FUN_006c5410): a held frame laid over the frame at a weight.
    Blend      = 8,
    // Bot: FFX copying the frame, or one held frame, into a held frame (FUN_00692c40 into any HeldFrame).
    Hold       = 9,
    // Bot: Brightness (FUN_00695440): FFX's brightness setting added to the frame's colour.
    Brightness = 10,
    // Bot: Distortion (FUN_006531b0): DttSpecial effects sampling the frame FFX held for them in rt+0xa8.
    Distortion = 11,
    // Bot: The transparent pass (FUN_00650670): the scene's effects and transparent meshes, after its opaque draws.
    Transparent = 12,
}
