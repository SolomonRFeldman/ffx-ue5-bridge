using Fahrenheit;

namespace FfxUe5;

// Bot: The renderer's render targets and which held frame each one is. A target is {texture, notReady}; FFX reads its
// texture only while notReady is clear. A texture keeps the D3D view effects sample it through at +0x30.
internal static unsafe class FfxRenderTargets
{
    private const nint RendererPointerRva = 0x8CB9D8;
    private const int  RendererTargets    = 0x10CC;
    private const int  LiveTarget         = 0x8C;
    private const int  HeldTargetA        = 0x1232C;
    private const int  HeldTargetB        = 0xA8;
    private const int  HeldTargetC        = 0xAC;
    private const int  TextureView        = 0x30;

    // Bot: Brightness (FUN_00695440) reads the float at rt+0x12328.
    private const int BrightnessSetting = 0x12328;

    // Bot: Blur (FUN_006c4cf0, singleton at 0xcdebfc) keeps its trail in the target at +0x18.
    private const nint BlurPointerRva       = 0x8DEBFC;
    private const int  BlurAccumulateTarget = 0x18;

    private static readonly nint ImageBase = (nint)FhUtil.ptr_at<byte>(0);

    public static nint Targets()
    {
        nint renderer = *(nint*)(ImageBase + RendererPointerRva);
        return renderer == 0 ? 0 : *(nint*)(renderer + RendererTargets);
    }

    public static float Brightness(nint targets) => *(float*)(targets + BrightnessSetting);

    public static HeldFrame OfTarget(nint targets, nint target)
    {
        if (targets == 0 || target == 0) return HeldFrame.None;
        foreach ((HeldFrame held, nint candidate) in Candidates(targets))
            if (target == candidate) return held;
        return HeldFrame.None;
    }

    public static HeldFrame OfTexture(nint targets, nint texture)
    {
        if (targets == 0 || texture == 0) return HeldFrame.None;
        foreach ((HeldFrame held, nint candidate) in Candidates(targets))
            if (texture == TextureOf(candidate)) return held;
        return HeldFrame.None;
    }

    // Bot: Render thread; the held frame a draw samples through this shader resource view.
    public static HeldFrame OfView(nint view)
    {
        nint targets = Targets();
        if (targets == 0 || view == 0) return HeldFrame.None;
        foreach ((HeldFrame held, nint candidate) in Candidates(targets))
        {
            nint texture = TextureOf(candidate);
            if (texture != 0 && view == *(nint*)(texture + TextureView)) return held;
        }
        return HeldFrame.None;
    }

    private static (HeldFrame, nint)[] Candidates(nint targets) =>
    [
        (HeldFrame.Live,       *(nint*)(targets + LiveTarget)),
        (HeldFrame.HeldA,      *(nint*)(targets + HeldTargetA)),
        (HeldFrame.HeldB,      *(nint*)(targets + HeldTargetB)),
        (HeldFrame.HeldC,      *(nint*)(targets + HeldTargetC)),
        (HeldFrame.Accumulate, BlurTrailTarget()),
    ];

    private static nint BlurTrailTarget()
    {
        nint blur = *(nint*)(ImageBase + BlurPointerRva);
        return blur == 0 ? 0 : *(nint*)(blur + BlurAccumulateTarget);
    }

    private static nint TextureOf(nint target) =>
        target == 0 || *(byte*)(target + 4) != 0 ? 0 : *(nint*)target;
}
