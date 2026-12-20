using System;
using System.Diagnostics;
using System.IO;
using System.Text;

namespace FfxGameHarness;

// Bot: What the repo's own scripts say about this machine: the folder of FFX.exe (game-folder.ps1) and the local settings
// file, which is in the main checkout (local-settings.ps1).
internal sealed record RepoPaths(string GameFolder, string SettingsFile)
{
    public static RepoPaths Read()
    {
        string root = Root().Replace("'", "''");
        string command = "[Console]::OutputEncoding = [Text.Encoding]::UTF8; "
                       + $"try {{ & '{root}\\game-folder.ps1'; . '{root}\\local-settings.ps1'; Get-LocalSettingsFile }} "
                       + "catch { [Console]::Error.WriteLine($_.Exception.Message); exit 1 }";

        using Process pwsh = Process.Start(new ProcessStartInfo("pwsh", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", command])
        {
            UseShellExecute        = false,
            CreateNoWindow         = true,
            RedirectStandardOutput = true,
            RedirectStandardError  = true,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding  = Encoding.UTF8,
        })!;
        var error = pwsh.StandardError.ReadToEndAsync();
        string[] lines = pwsh.StandardOutput.ReadToEnd().Split('\n', StringSplitOptions.TrimEntries | StringSplitOptions.RemoveEmptyEntries);
        pwsh.WaitForExit();
        if (pwsh.ExitCode != 0) throw new HarnessException(error.Result.Trim());
        return new RepoPaths(lines[0], lines[1]);
    }

    // Bot: The checkout this exe was built in; a git worktree's .git is a file.
    private static string Root()
    {
        for (DirectoryInfo? dir = new(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
        {
            if (Path.Exists(Path.Combine(dir.FullName, ".git"))) return dir.FullName;
        }
        throw new HarnessException($"no git checkout above {AppContext.BaseDirectory}; build ffx-game-harness inside its repo");
    }
}
