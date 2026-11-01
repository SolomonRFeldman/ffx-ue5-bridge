using System.IO;
using System.Text.Json;

namespace FfxGameHarness;

// Bot: Machine-specific settings, from ffx-game-harness/harness.local.json (not source controlled).
internal sealed record HarnessConfig(string Ue5Editor, string Ue5Project)
{
    public string Ue5PluginDir => Path.Combine(Path.GetDirectoryName(Ue5Project)!, "Plugins", "FFXBridge");

    public static HarnessConfig Load(HarnessPaths paths)
    {
        if (!File.Exists(paths.ConfigFile))
            throw new HarnessException($"no {paths.ConfigFile}; create it with {{\"ue5_editor\": \"...UnrealEditor.exe\", \"ue5_project\": \"...uproject\"}}");

        return JsonSerializer.Deserialize<HarnessConfig>(File.ReadAllText(paths.ConfigFile), HarnessProtocol.Json)
            ?? throw new HarnessException($"{paths.ConfigFile} is empty");
    }
}
