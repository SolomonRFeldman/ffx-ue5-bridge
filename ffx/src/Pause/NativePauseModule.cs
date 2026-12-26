using System.IO;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: While UE5 asks for a pause, FFX pauses itself the way its Esc menu does, without the menu: it skips its game
// update and draws a held frame, its audio and movie pause, and the paused span stays out of its stream clock. FFX keeps
// stepping and presenting through it, so the frame gate runs on. A pause ends when UE5 stops answering.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class NativePauseModule : FhModule
{
    // Bot: FUN_0063da80, "is the Esc menu open or opening". The app's render, update and end of frame ask it, all on the
    // game thread (measured: never the D3D thread); a yes
    // after a Present pauses the app (vtable +0x28, FUN_0042f4f0), and the first no resumes it.
    private const nint OffsetIsEscMenuOpen = 0x23DA80;

    // Bot: FUN_0068f940 and FUN_0068ff60, the Esc menu's audio and movie pause and resume, on its object DAT_00ccc870.
    private const nint OffsetPauseAudio  = 0x28F940;
    private const nint OffsetResumeAudio = 0x28FF60;
    private const nint OffsetEscMenu     = 0x8CC870;

    // Bot: FUN_00641420, FFX's clock; DAT_00ccc868, the paused span its stream clock (FUN_00821e80) subtracts so it
    // doesn't fast-forward to catch up.
    private const nint OffsetClock      = 0x241420;
    private const nint OffsetPausedSpan = 0x8CC868;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_IsEscMenuOpen();

    private static FhCallHandle<d_IsEscMenuOpen> IsEscMenuOpen
        => new(new FhCallLocation("FFX.exe", OffsetIsEscMenuOpen));

    private readonly StateSender<PlayState> _playState = Ue5Channels.SendState<PlayState>("ffx.play-state");
    private readonly StateReceiver<PauseRequest> _request = Ue5Channels.ReceiveState<PauseRequest>("ffx.pause");

    private uint _followedStep;
    private bool _paused;
    private long _pausedAt;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (!IsEscMenuOpen.hook(this, h_is_esc_menu_open))
            _logger.Warning("Failed to hook FFX's Esc menu check; UE5 can't pause FFX.");
        return true;
    }

    private int h_is_esc_menu_open()
    {
        FollowUe5Pause();
        int escMenuOpen = IsEscMenuOpen.chain_from(h_is_esc_menu_open).fnptr!();
        return _paused ? 1 : escMenuOpen;
    }

    // Bot: Once per frame step, so every check within one frame gives the same answer.
    private void FollowUe5Pause()
    {
        uint step = FrameSequence.Current;
        if (step == _followedStep) return;
        _followedStep = step;
        _playState.Set(new PlayState(FfxPlayState.InPlay));

        bool requested = _request.TryGet(out PauseRequest request) && request.Paused && FrameGateChannel.UeAlive;
        if (requested == _paused) return;

        _paused = requested;
        if (requested) Pause();
        else           Resume();
    }

    private void Pause()
    {
        _pausedAt = Clock();
        CallOnEscMenu(OffsetPauseAudio);
    }

    private void Resume()
    {
        *FhUtil.ptr_at<long>(OffsetPausedSpan) += Clock() - _pausedAt;
        CallOnEscMenu(OffsetResumeAudio);
    }

    private void CallOnEscMenu(nint offset)
    {
        nint escMenu = *FhUtil.ptr_at<nint>(OffsetEscMenu);
        if (escMenu == 0)
        {
            _logger.Warning("FFX's Esc menu object doesn't exist yet; its audio isn't paused or resumed.");
            return;
        }
        ((delegate* unmanaged[Thiscall]<nint, void>)FhUtil.ptr_at<byte>(offset))(escMenu);
    }

    private static long Clock() => ((delegate* unmanaged[Cdecl]<long>)FhUtil.ptr_at<byte>(OffsetClock))();
}
