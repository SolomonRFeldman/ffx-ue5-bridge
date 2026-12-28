using Fahrenheit;

namespace FfxUe5;

// Bot: The channel ffx.config: the eight settings of FFX's Config menu, which are part of the save, and the language of its
// text, which is set as FFX starts.
internal readonly record struct ConfigRecord(
    FhLangId Language,
    bool OriginalSoundtrack,
    bool Subtitles,
    bool SpeakerNames,
    bool CursorMemory,
    bool Help,
    bool ShortSummons,
    bool Map,
    bool Vibration);

// Bot: The channel ffx.config.change: a setting UE5 changes.
internal readonly record struct ConfigChange(ConfigSetting Setting, bool On);

internal enum ConfigSetting : byte
{
    OriginalSoundtrack,
    Subtitles,
    SpeakerNames,
    CursorMemory,
    Help,
    ShortSummons,
    Map,
    Vibration,
}
