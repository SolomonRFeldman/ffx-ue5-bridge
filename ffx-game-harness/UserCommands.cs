using System;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: The user's side of the harness: claim it (agents keep off), return it, see its status, or stop the daemon before
// rebuilding ffx-game-harness, which leaves the runner running and is refused while the harness is leased or claimed
// unless forced.
internal static class UserCommands
{
    public const string Usage = "usage: ffx-game-harness status | claim | return | stop-daemon [--force]   (agents use: ffx-game-harness mcp)";

    public static async Task<int> RunAsync(string[] args)
    {
        (string? method, object? parameters) = args switch
        {
            ["status" or "claim" or "return"] => (args[0], null),
            ["stop-daemon"]                   => ("shutdown", null),
            ["stop-daemon", "--force"]        => ("shutdown", new { Force = true }),
            _                                 => ((string?)null, (object?)null),
        };
        if (method == null)
        {
            Console.Error.WriteLine(Usage);
            return 2;
        }

        await using var harness = new HarnessClient("user");
        try
        {
            Console.WriteLine((await harness.CallAsync(method, parameters, CancellationToken.None))?.ToJsonString(new(HarnessProtocol.Json) { WriteIndented = true }));
            return 0;
        }
        catch (HarnessException ex)
        {
            Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
