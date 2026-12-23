using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Holds FFX's Music, Voice and SFX at the levels UE5's settings send. A change is posted to FFX's sound thread as it
// arrives, and FFX's own applying of its config (at boot and from its options) is followed by UE5's levels again.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class AudioLevelsModule : FhModule
{
    // Bot: FUN_0067a600, posts Master, Music, Voice and SFX from FFX's config to its sound thread.
    private const nint OffsetApplySoundConfig = 0x27A600;
    private static readonly TimeSpan CheckEvery = TimeSpan.FromMilliseconds(50);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_ApplySoundConfig();

    private static FhCallHandle<d_ApplySoundConfig> ApplySoundConfig
        => new(new FhCallLocation("FFX.exe", OffsetApplySoundConfig));

    private readonly AudioLevelsChannel _channel = new();
    private readonly FfxSoundCommands _commands = new();
    private uint _appliedVersion;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel.Open(_logger);
        if (!ApplySoundConfig.hook(this, h_apply_sound_config))
        {
            _logger.Error("[audio-levels] Failed to hook FFX's sound config; UE5's Music, Voice and SFX levels won't reach FFX.");
            return false;
        }

        new Thread(FollowUe5Levels) { IsBackground = true, Name = "ffx-ue5-bridge audio levels" }.Start();
        return true;
    }

    private void h_apply_sound_config()
    {
        ApplySoundConfig.chain_from(h_apply_sound_config).fnptr!();
        ApplyUe5Levels();
    }

    private void FollowUe5Levels()
    {
        while (true)
        {
            Thread.Sleep(CheckEvery);
            if (_channel.Version != Volatile.Read(ref _appliedVersion)) ApplyUe5Levels();
        }
    }

    private void ApplyUe5Levels()
    {
        uint version = _channel.Version;
        if (version == 0) return;

        if (_commands.TryApply(_channel.Levels)) Volatile.Write(ref _appliedVersion, version);
    }
}
