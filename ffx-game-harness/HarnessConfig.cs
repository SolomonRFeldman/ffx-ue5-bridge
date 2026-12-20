using System.IO;

namespace FfxGameHarness;

// Bot: The UE5 editor and project the harness runs, from the local settings.
internal sealed record HarnessConfig(string Ue5Editor, string Ue5Project)
{
    public const string ProjectSetting = "ue5_project";

    public string Ue5PluginDir => Path.Combine(Path.GetDirectoryName(Ue5Project)!, "Plugins", "FFXBridge");

    public static HarnessConfig Load(LocalSettings settings)
        => new(settings.Require("ue5_editor", "add the path of UnrealEditor.exe"), settings.Require(ProjectSetting, "add the path of the .uproject"));
}
