using System;
using System.Collections.Generic;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace FfxGameHarness;

internal interface IMethodGroup
{
    IEnumerable<HarnessMethod> Methods();
}

// Bot: Every method agents may call, by name, and the catalog the MCP server builds its tools from. The catalog's
// version changes whenever a method, a parameter or a description does.
internal sealed class MethodRegistry
{
    private readonly Dictionary<string, HarnessMethod> _methods;

    public MethodRegistry(IEnumerable<IMethodGroup> groups)
    {
        List<HarnessMethod> methods = groups.SelectMany(g => g.Methods()).ToList();
        _methods = methods.ToDictionary(m => m.Name);

        List<CatalogMethod> described = methods.Select(m => m.Describe()).ToList();
        Catalog = new HarnessCatalog(VersionOf(described), described);
    }

    public HarnessCatalog Catalog { get; }

    public HarnessMethod? Find(string name) => _methods.GetValueOrDefault(name);

    private static string VersionOf(List<CatalogMethod> methods)
    {
        byte[] json = Encoding.UTF8.GetBytes(JsonSerializer.Serialize(methods, HarnessProtocol.Json));
        return Convert.ToHexString(SHA256.HashData(json))[..16].ToLowerInvariant();
    }
}
