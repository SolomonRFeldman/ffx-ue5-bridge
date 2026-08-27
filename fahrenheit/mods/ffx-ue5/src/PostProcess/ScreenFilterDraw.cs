namespace FfxUe5;

// Bot: Which screen shaders FFX ran on a frame. It freezes the screen with a resource copy no draw
// hook sees, so the draws themselves are the only mark these left.
internal static class ScreenFilterDraw
{
    public const byte BlendFrame   = 1 << 0;
    public const byte BrokenScreen = 1 << 1;
    public const byte ScreenCover  = 1 << 2;
}
