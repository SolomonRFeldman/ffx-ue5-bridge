using Fahrenheit;

namespace FfxUe5;

// Bot: Sets FFX's own Music, Voice and SFX levels the way its options do: by posting to its sound command queue, which
// its sound thread runs. FFX's Master, which scales each, is held full, whatever FFX's own options or Mute last posted.
internal sealed unsafe class FfxSoundCommands
{
    // Bot: DAT_00ce9010, FFX's sound command queue. FUN_006fa300 (registCommand) posts to it under the queue's mutex,
    // so any thread may post.
    private const nint OffsetCommandQueue  = 0x8E9010;
    private const nint OffsetRegistCommand = 0x2FA300;

    // Bot: The ids FUN_0067a600 posts with the config's percent; their handlers (table 0xC3A368) set FfxFmod +0x18,
    // +0x1C, +0x20 and +0x24.
    private const int SetMasterVolume = 0x42;
    private const int SetMusicVolume  = 0x43;
    private const int SetVoiceVolume  = 0x44;
    private const int SetSfxVolume    = 0x45;
    private const int FullVolume      = 100;

    // Bot: False before FFX has made its queue; FFX then applies its config at boot, which AudioLevelsModule follows.
    public bool TryApply(AudioLevels levels)
    {
        nint queue = *FhUtil.ptr_at<nint>(OffsetCommandQueue);
        if (queue == 0) return false;

        Post(queue, SetMasterVolume, FullVolume);
        Post(queue, SetMusicVolume, levels.Music);
        Post(queue, SetVoiceVolume, levels.Voice);
        Post(queue, SetSfxVolume, levels.Sfx);
        return true;
    }

    private static void Post(nint queue, int command, int percent)
        => ((delegate* unmanaged[Thiscall]<nint, int, int, int, int, int, int>)FhUtil.ptr_at<byte>(OffsetRegistCommand))(queue, command, percent, 0, 0, 0);
}
