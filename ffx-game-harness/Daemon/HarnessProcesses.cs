using System;
using System.Diagnostics;
using System.Linq;
using System.Runtime.InteropServices;

namespace FfxGameHarness;

// Bot: The running processes of the harness's games, by name: every FFX and fhstage0, but only the editors open on the
// harness's UE5 project, so an editor on another project (another agent's lab, say) neither holds the harness for the
// user nor is captured as UE5's window.
internal sealed class HarnessProcesses(HarnessPaths paths)
{
    public const string Editor = "UnrealEditor";

    private readonly Lazy<string?> _project = new(() => paths.Settings.Find(HarnessConfig.ProjectSetting) is { } project ? Normalise(project) : null);

    public Process[] ByName(string name)
    {
        Process[] running = Process.GetProcessesByName(name);
        return name == Editor ? running.Where(OpensProject).ToArray() : running;
    }

    private bool OpensProject(Process editor)
        => _project.Value is { } project
           && (CommandLine(editor.Id) is not { } commandLine || Normalise(commandLine).Contains(project, StringComparison.OrdinalIgnoreCase));

    private static string Normalise(string path) => path.Replace('/', '\\');

    // Bot: Null when Windows won't say (an elevated editor, or one that just exited); such an editor counts as on the
    // project, so a user's editor is never missed.
    private static string? CommandLine(int pid)
    {
        nint process = OpenProcess(QueryLimitedInformation, false, pid);
        if (process == 0) return null;
        try
        {
            NtQueryInformationProcess(process, ProcessCommandLineInformation, 0, 0, out int length);
            if (length == 0) return null;
            nint buffer = Marshal.AllocHGlobal(length);
            try
            {
                if (NtQueryInformationProcess(process, ProcessCommandLineInformation, buffer, length, out _) != 0) return null;
                var text = Marshal.PtrToStructure<UnicodeString>(buffer);
                return Marshal.PtrToStringUni(text.Buffer, text.Length / 2);
            }
            finally { Marshal.FreeHGlobal(buffer); }
        }
        finally { CloseHandle(process); }
    }

    private const uint QueryLimitedInformation       = 0x1000;
    private const int  ProcessCommandLineInformation = 60;

    [StructLayout(LayoutKind.Sequential)]
    private struct UnicodeString
    {
        public ushort Length;
        public ushort MaximumLength;
        public nint   Buffer;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern nint OpenProcess(uint access, bool inheritHandle, int pid);

    [DllImport("kernel32.dll")]
    private static extern bool CloseHandle(nint handle);

    [DllImport("ntdll.dll")]
    private static extern int NtQueryInformationProcess(nint process, int informationClass, nint information, int length, out int returnLength);
}
