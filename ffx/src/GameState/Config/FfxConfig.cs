using System;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: FFX's settings, read and written as its Config menu does: in the save, and for two of them also where FFX uses them.
internal static unsafe class FfxConfig
{
    // Bot: FUN_008cc170, tells the sound thread which soundtrack the save asks for.
    private const nint OffsetApplySoundtrack = 0x4CC170;

    // Bot: FUN_00872480, tells the pad whether the save lets it vibrate.
    private const nint OffsetApplyVibration = 0x472480;

    public static ConfigRecord Read()
    {
        var save = Globals.save_data;
        return new ConfigRecord(
            FhLanguage.lang_text,
            save->soundtrack_type,
            save->config_subtitles,
            save->config_subtitles_names,
            save->config_memory_cursor,
            save->config_show_help,
            !save->config_short_aeons,
            save->config_show_map,
            save->config_vibrate);
    }

    public static void Write(ConfigChange change)
    {
        var save = Globals.save_data;
        switch (change.Setting)
        {
            case ConfigSetting.OriginalSoundtrack:
                save->soundtrack_type = change.On;
                Call(OffsetApplySoundtrack);
                break;
            case ConfigSetting.Subtitles:    save->config_subtitles       = change.On; break;
            case ConfigSetting.SpeakerNames: save->config_subtitles_names = change.On; break;
            case ConfigSetting.CursorMemory: save->config_memory_cursor   = change.On; break;
            case ConfigSetting.Help:         save->config_show_help       = change.On; break;
            // Bot: Fahrenheit's name has it the wrong way round: the bit is set for full-length summons.
            case ConfigSetting.ShortSummons: save->config_short_aeons     = !change.On; break;
            case ConfigSetting.Map:          save->config_show_map        = change.On; break;
            case ConfigSetting.Vibration:
                save->config_vibrate = change.On;
                Call(OffsetApplyVibration);
                break;
            default: throw new ArgumentOutOfRangeException(nameof(change), change.Setting, "FFX has no such setting.");
        }
    }

    private static void Call(nint offset) => ((delegate* unmanaged[Cdecl]<void>)FhUtil.ptr_at<byte>(offset))();
}
