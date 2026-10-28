using System.Diagnostics;

namespace FfxGameHarness;

// Bot: Windows session 0 has no desktop: games and editors started from it can't create a window.
internal static class DesktopSession
{
    public static void Require(string what)
    {
        if (Process.GetCurrentProcess().SessionId == 0)
            throw new HarnessException($"the harness daemon runs in Windows session 0, which has no desktop, so {what} can't start; " +
                                       "run Claude Code (or `ffx-game-harness daemon`) from a terminal on the desktop");
    }
}
