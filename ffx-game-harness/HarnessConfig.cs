namespace FfxGameHarness;

// Bot: The UE5 editor the harness runs, from the local settings.
internal sealed record HarnessConfig(string Ue5Editor)
{
    public static HarnessConfig Load(LocalSettings settings)
        => new(settings.Require("ue5_editor", "add the path of UnrealEditor.exe"));
}
