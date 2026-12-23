using System.IO;

namespace FfxGameHarness;

// Bot: The Unreal Engine the harness builds and runs a checkout's project with, the one its .uproject names (ue5-project.ps1).
internal sealed record Ue5Engine(string Root)
{
    public string Editor   => Path.Combine(Root, "Engine", "Binaries", "Win64", "UnrealEditor.exe");
    public string BuildBat => Path.Combine(Root, "Engine", "Build", "BatchFiles", "Build.bat");

    public static Ue5Engine Locate(Checkout checkout) =>
        new(RepoScripts.Run($@". .\ue5-tools\ue5-project.ps1; Get-Ue5Engine '{checkout.Ue5Project.Replace("'", "''")}'")[0]);
}
