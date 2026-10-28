using System;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: The user's side of the harness: claim it (agents keep off), return it (agents may drive the user's running
// processes, never stop them), see its status, or stop the daemon before rebuilding ffx-game-harness.
internal static class UserCommands
{
    public const string Usage = "usage: ffx-game-harness status | claim | return | stop-daemon   (agents use: ffx-game-harness mcp)";

    public static async Task<int> RunAsync(string command)
    {
        string? method = command switch
        {
            "status" or "claim" or "return" => command,
            "stop-daemon"                   => "shutdown",
            _                               => null,
        };
        if (method == null)
        {
            Console.Error.WriteLine(Usage);
            return 2;
        }

        await using var harness = new HarnessClient("user");
        try
        {
            Console.WriteLine((await harness.CallAsync(method, null, CancellationToken.None))?.ToJsonString(new(HarnessProtocol.Json) { WriteIndented = true }));
            return 0;
        }
        catch (HarnessException ex)
        {
            Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
