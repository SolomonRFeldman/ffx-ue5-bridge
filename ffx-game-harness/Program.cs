using System;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: "mcp" serves an agent over stdio, "daemon" owns the harness, anything else is a user command.
internal static class Program
{
    public static Task<int> Main(string[] args) => args.Length == 0
        ? Task.FromResult(Fail())
        : args[0] switch
        {
            "mcp"    => McpHost.RunAsync(args[1..]),
            "daemon" => HarnessDaemon.RunAsync(args[1..]),
            _        => UserCommands.RunAsync(args),
        };

    private static int Fail()
    {
        Console.Error.WriteLine(UserCommands.Usage);
        return 2;
    }
}
