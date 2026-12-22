using System;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Shows FFX's opening logos, which Fahrenheit replaces with its own, in UE5. FFX plays them in a loop of its own
// before its first frame step or game update, so each pass of that loop starts a frame here and is announced to UE5,
// which then shows it as any other. The logos wait in the BootHold for UE5, except in ffx-game-harness's runs.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class OpeningSequenceModule : FhModule
{
    // Bot: FUN_0066b2e0 draws one pass of the opening; its loop in FUN_006416c0 is its only caller.
    private const nint OffsetDrawOpening = 0x26B2E0;

    // Bot: The operand of the Sleep(33) that ends each pass, the opening's only limiter.
    private const nint OffsetPassSleep = 0x26B344;
    private const byte PassSleepMilliseconds = 33;
    private const uint PageExecuteReadWrite  = 0x40;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_DrawOpening(nint renderer);

    // Bot: Raised on the game thread as each pass of the opening begins its frame.
    public static event Action? FrameStarted;

    private readonly CachedCall<d_DrawOpening> _drawOpening = CachedCall<d_DrawOpening>.InFfx(OffsetDrawOpening);
    private readonly bool _waitsForUe5 = Environment.GetEnvironmentVariable(GameHarnessLayout.LaunchFlag) == null;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (!_drawOpening.Hook(this, h_draw_opening))
            _logger.Warning("Failed to hook FFX's opening; UE5 can't show its logos.");
        return true;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private int h_draw_opening(nint renderer)
    {
        if (_waitsForUe5) FrameGate.Shared.AwaitBootRelease(_logger);
        bool pacedByUe5 = FrameGate.Shared.BeginFrame(_logger);
        SetPassSleep(pacedByUe5 ? (byte)0 : PassSleepMilliseconds);
        FrameStarted?.Invoke();
        return _drawOpening.Next(renderer);
    }

    private static void SetPassSleep(byte milliseconds)
    {
        byte* operand = FhUtil.ptr_at<byte>(OffsetPassSleep);
        if (*operand == milliseconds) return;

        using var writable = new FhVirtualProtectScope<byte>(operand, sizeof(byte), PageExecuteReadWrite);
        *operand = milliseconds;
    }
}
