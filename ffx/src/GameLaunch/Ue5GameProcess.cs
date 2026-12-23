using System;
using System.Diagnostics;
using System.IO;

namespace FfxUe5;

// Bot: The packaged UE5 game a release has in the mod's folder. It joins the job Fahrenheit's stage0 keeps FFX in, which
// ends it with FFX, a crash included.
internal sealed class Ue5GameProcess(string modDirectory)
{
    private readonly string _executable = Path.Join(modDirectory, "FFXUE5Bridge.exe");

    private Process? _process;

    public bool IsInstalled => File.Exists(_executable);

    public int Start(Action onExited)
    {
        _process = new Process
        {
            StartInfo           = new ProcessStartInfo(_executable) { WorkingDirectory = modDirectory, UseShellExecute = false },
            EnableRaisingEvents = true,
        };
        _process.Exited += (_, _) => onExited();
        _process.Start();
        return _process.Id;
    }
}
