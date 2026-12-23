namespace FfxGameHarness;

// Bot: What the repo's own scripts say about this machine: Fahrenheit's folder
// (fahrenheit-folder.ps1), and the main checkout (main-checkout.ps1).
internal sealed record RepoPaths(string FahrenheitFolder, string MainCheckout)
{
    public static RepoPaths Read()
    {
        string[] lines = RepoScripts.Run(@"& .\fahrenheit-folder.ps1; & .\main-checkout.ps1");
        return new RepoPaths(lines[0], lines[1]);
    }
}
