namespace FfxGameHarness;

// Bot: The folder of the FFX.exe to play (game-folder.ps1), looked up at each use, as Fahrenheit's launcher can change it any time.
internal static class GameFolder
{
    public static string Locate() => RepoScripts.Run(@"& .\game-folder.ps1")[0];
}
