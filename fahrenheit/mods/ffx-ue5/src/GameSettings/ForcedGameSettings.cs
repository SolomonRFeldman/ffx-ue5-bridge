namespace FfxUe5;

// Bot: The graphics and sound options FFX's config holds under UE5. Options that only shape FFX's own final picture
// are off; options that feed the draws UE5 mirrors are at FFX's High preset. UE5 owns the sound levels, so FFX's own
// Master is full and never muted. The player's own values are kept aside, so they are what FFX writes back to
// GameSetting.ini.
internal sealed unsafe class ForcedGameSettings
{
    // Bot: Config ids are the keys' order in GameSetting.ini (FUN_00401e00's key table at 0xC8A248); the config is an
    // int per id. Enum options hold the index into the key's value names, e.g. Anisotropic "1","2","4","8","16".
    private enum ConfigId
    {
        ScreenMode      = 2,
        Quality         = 3,
        Mute            = 4,
        MasterVolume    = 5,
        Brightness      = 9,
        Anisotropic     = 11,
        Shadow          = 12,
        TextureQuality  = 13,
        Msaa            = 14,
        ColorCorrection = 15,
        PostAa          = 16,
        UnsharpMask     = 17,
        Hdao            = 18,
    }

    // Bot: For Mute, any other value silences every level (FUN_0067a600).
    private const int Off                = 0;
    private const int Borderless         = 2; // Bot: SM_BORDERLESS
    // Bot: VQ_CUSTOM; any other quality replaces Anisotropic..HDAO with its preset (table at 0xB7CBA8) on load.
    private const int CustomQuality      = 3;
    private const int NeutralBrightness  = 50;
    private const int FullVolume         = 100;
    private const int Anisotropic16x     = 4;
    private const int HighPresetShadow   = 1;
    private const int HighTextureQuality = 0; // Bot: TQ_HIGH

    private static readonly (ConfigId Id, int Value)[] Forced =
    [
        (ConfigId.ScreenMode,      Borderless),
        (ConfigId.Quality,         CustomQuality),
        (ConfigId.Mute,            Off),
        (ConfigId.MasterVolume,    FullVolume),
        (ConfigId.Brightness,      NeutralBrightness),
        (ConfigId.Anisotropic,     Anisotropic16x),
        (ConfigId.Shadow,          HighPresetShadow),
        (ConfigId.TextureQuality,  HighTextureQuality),
        (ConfigId.Msaa,            Off),
        (ConfigId.ColorCorrection, Off),
        (ConfigId.PostAa,          Off),
        (ConfigId.UnsharpMask,     Off),
        (ConfigId.Hdao,            Off),
    ];

    private readonly int[] _playerValues = new int[Forced.Length];
    private bool _applied;

    public void Apply(int* config)
    {
        for (int i = 0; i < Forced.Length; i++)
        {
            _playerValues[i] = config[(int)Forced[i].Id];
            config[(int)Forced[i].Id] = Forced[i].Value;
        }
        _applied = true;
    }

    public void WithPlayerValues(int* config, System.Action action)
    {
        if (!_applied)
        {
            action();
            return;
        }

        for (int i = 0; i < Forced.Length; i++) config[(int)Forced[i].Id] = _playerValues[i];
        action();
        for (int i = 0; i < Forced.Length; i++) config[(int)Forced[i].Id] = Forced[i].Value;
    }
}
