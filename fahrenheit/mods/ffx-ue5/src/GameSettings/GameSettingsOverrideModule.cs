using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Puts ForcedGameSettings into FFX's config as GameSetting.ini is read, before WinMain sets up graphics and input
// from it, and hands FFX the player's values whenever it writes the file back.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class GameSettingsOverrideModule : FhModule
{
    // Bot: FUN_00401cb0, WinMain's one read of GameSetting.ini into the config (DAT_022fb504), ECX = config.
    private const nint LoadConfigRva = 0x1CB0;
    // Bot: FUN_00401d80, writes the whole config to GameSetting.ini (FFX's Esc option menu pages), ECX = config.
    private const nint SaveConfigRva = 0x1D80;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_ConfigFile(int* config);

    private static FhCallHandle<d_ConfigFile> LoadConfig => new(new FhCallLocation("FFX.exe", LoadConfigRva));
    private static FhCallHandle<d_ConfigFile> SaveConfig => new(new FhCallLocation("FFX.exe", SaveConfigRva));

    private readonly ForcedGameSettings _forced = new(FfxKeyBindings.DefaultConfigValues());

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        // Bot: Save first: forced values must never reach the config unless a save can still hand FFX the player's.
        bool hooked = SaveConfig.hook(this, h_save_config) && LoadConfig.hook(this, h_load_config);
        if (!hooked) _logger.Error("[game-settings] Failed to hook FFX's GameSetting.ini load and save; FFX keeps the player's graphics options and key bindings.");
        return hooked;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvThiscall)])]
    private void h_load_config(int* config)
    {
        LoadConfig.chain_from(h_load_config).fnptr!(config);
        _forced.Apply(config);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvThiscall)])]
    private void h_save_config(int* config)
        => _forced.WithPlayerValues(config, () => SaveConfig.chain_from(h_save_config).fnptr!(config));
}
