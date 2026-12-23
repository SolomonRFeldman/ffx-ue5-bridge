using System;
using System.Diagnostics;
using System.IO;
using System.Text;

namespace FfxGameHarness;

// Bot: Runs PowerShell in the root of the checkout this exe was built in, for what that repo's scripts find out.
internal static class RepoScripts
{
    // Bot: The lines the command outputs; what it throws becomes a HarnessException.
    public static string[] Run(string command)
    {
        string guarded = "[Console]::OutputEncoding = [Text.Encoding]::UTF8; "
                       + $"try {{ {command} }} catch {{ [Console]::Error.WriteLine($_.Exception.Message); exit 1 }}";

        using Process pwsh = Process.Start(new ProcessStartInfo("pwsh", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", guarded])
        {
            WorkingDirectory       = Root(),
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
        return lines;
    }

    // Bot: A git worktree's .git is a file.
    private static string Root()
    {
        for (DirectoryInfo? dir = new(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
        {
            if (Path.Exists(Path.Combine(dir.FullName, ".git"))) return dir.FullName;
        }
        throw new HarnessException($"no git checkout above {AppContext.BaseDirectory}; build ffx-game-harness inside its repo");
    }
}
