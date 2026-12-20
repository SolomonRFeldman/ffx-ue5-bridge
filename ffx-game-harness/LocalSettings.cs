using System.IO;
using System.Text.Json.Nodes;

namespace FfxGameHarness;

// Bot: This machine's settings, the main checkout's ffx-game-harness/harness.local.json (not source controlled), which
// the repo's scripts read too (local-settings.ps1).
internal sealed class LocalSettings(string file)
{
    public string? Find(string name) => File.Exists(file) ? (string?)JsonNode.Parse(File.ReadAllText(file))?[name] : null;

    public string Require(string name, string fix) => Find(name) ?? throw new HarnessException($"no {name} in {file}; {fix}");
}
