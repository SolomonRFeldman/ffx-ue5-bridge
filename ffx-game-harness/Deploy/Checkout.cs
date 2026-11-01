using System.IO;
using System.Text.Json.Serialization;

namespace FfxGameHarness;

// Bot: A copy of the repo an agent builds in: the game folder itself, or a git worktree of it.
internal sealed class Checkout
{
    private Checkout(string root) => Root = root;

    public string Root        { get; }
    [JsonIgnore] public string ModBuildDir => Path.Combine(ModDirOf(Root), "bin");
    [JsonIgnore] public string PluginDir   => Path.Combine(Root, "ue5-plugins", "FFXBridge");
    [JsonIgnore] public string ScenarioDir => Path.Combine(Root, "ffx-game-harness", "Scenarios");

    public static string ModDirOf(string root) => Path.Combine(root, "fahrenheit", "mods", "ffx-ue5");

    public static Checkout At(string path)
    {
        if (!Path.IsPathFullyQualified(path)) throw new HarnessException($"checkout must be an absolute path, got '{path}'");

        string root = Path.TrimEndingDirectorySeparator(Path.GetFullPath(path));
        if (!Directory.Exists(ModDirOf(root))) throw new HarnessException($"{root} isn't a checkout of this repo: it has no fahrenheit/mods/ffx-ue5");
        return new Checkout(root);
    }
}
