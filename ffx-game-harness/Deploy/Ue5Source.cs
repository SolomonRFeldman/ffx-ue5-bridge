using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace FfxGameHarness;

// Bot: The files of a checkout's UE5 project that decide what its editor runs.
internal static class Ue5Source
{
    private static readonly string[] Folders = ["Source", "Shaders", "Config", "ContentSource"];

    public static string HashOf(Checkout checkout)
    {
        if (!File.Exists(checkout.Ue5Project)) throw new HarnessException($"no {checkout.Ue5Project}; the checkout predates the project being in the repo");

        IEnumerable<string> files = Folders.Select(folder => Path.Combine(checkout.Ue5Dir, folder)).Where(Directory.Exists)
            .SelectMany(folder => Directory.EnumerateFiles(folder, "*", SearchOption.AllDirectories)).Append(checkout.Ue5Project);
        return ContentHash.Of(checkout.Ue5Dir, files.Select(file => Path.GetRelativePath(checkout.Ue5Dir, file)));
    }
}
