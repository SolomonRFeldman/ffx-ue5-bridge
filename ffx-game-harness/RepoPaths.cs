namespace FfxGameHarness;

// Bot: What the repo's own scripts say about this machine: the folder of FFX.exe (game-folder.ps1) and the local settings
// file, which is in the main checkout (local-settings.ps1).
internal sealed record RepoPaths(string GameFolder, string SettingsFile)
{
    public static RepoPaths Read()
    {
        string[] lines = RepoScripts.Run(@"& .\game-folder.ps1; . .\local-settings.ps1; Get-LocalSettingsFile");
        return new RepoPaths(lines[0], lines[1]);
    }
}
