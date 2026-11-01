using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;

namespace FfxGameHarness;

// Bot: A short hash of a set of files' relative paths and bytes, telling one build of them from another.
internal static class ContentHash
{
    public static string Of(string root, IEnumerable<string> relativePaths)
    {
        using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        foreach (string file in relativePaths.Order(StringComparer.OrdinalIgnoreCase))
        {
            byte[] bytes = File.ReadAllBytes(Path.Combine(root, file));
            hash.AppendData(Encoding.UTF8.GetBytes($"{file.ToLowerInvariant()}:{bytes.Length}:"));
            hash.AppendData(bytes);
        }
        return Convert.ToHexStringLower(hash.GetHashAndReset())[..12];
    }
}
