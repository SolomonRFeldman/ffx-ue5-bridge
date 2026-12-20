using System.IO;
using System.Text.Json.Serialization;

namespace FfxGameHarness;

// Bot: A copy of the repo an agent builds in: the main checkout, or a git worktree of it.
internal sealed class Checkout
{
    public const string Ue5ProjectFile = "FinalFantasyX.uproject";

    private Checkout(string root) => Root = root;

    public string Root        { get; }
    [JsonIgnore] public string ModBuildDir => Path.Combine(ModDirOf(Root), "bin");
    [JsonIgnore] public string Ue5Dir      => Path.Combine(Root, "ue5");
    [JsonIgnore] public string Ue5Project  => Path.Combine(Ue5Dir, Ue5ProjectFile);
    [JsonIgnore] public string ScenarioDir => Path.Combine(Root, "ffx-game-harness", "Scenarios");

    public static string ModDirOf(string root) => Path.Combine(root, "ffx");

    public static Checkout At(string path)
    {
        if (!Path.IsPathFullyQualified(path)) throw new HarnessException($"checkout must be an absolute path, got '{path}'");

        string root = Path.TrimEndingDirectorySeparator(Path.GetFullPath(path));
        if (!Directory.Exists(ModDirOf(root))) throw new HarnessException($"{root} isn't a checkout of this repo: it has no ffx folder");
        return new Checkout(root);
    }
}
