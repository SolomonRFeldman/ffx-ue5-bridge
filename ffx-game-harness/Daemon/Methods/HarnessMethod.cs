using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

internal enum ParamType { String, Integer, Number, Boolean, StringList }

// Bot: Drive methods need the lease, are refused while the user holds the harness, run one at a time, and leave no
// input running in FFX when they fail. Open methods anyone may call.
internal enum MethodAccess { Open, Drive }

// Bot: A parameter with no Default is required unless Optional, which reads as null when left out.
internal sealed record MethodParam(string Name, ParamType Type, string? Description, JsonNode? Default, bool Optional)
{
    public bool Required => Default is null && !Optional;

    public JsonObject Schema()
    {
        JsonObject schema = Type == ParamType.StringList
            ? new JsonObject { ["type"] = "array", ["items"] = new JsonObject { ["type"] = "string" } }
            : new JsonObject { ["type"] = Type switch
            {
                ParamType.String  => "string",
                ParamType.Integer => "integer",
                ParamType.Number  => "number",
                _                 => "boolean",
            } };
        if (Description != null) schema["description"] = Description;
        if (Default != null) schema["default"] = Default.DeepClone();
        return schema;
    }
}

internal static class Param
{
    public static MethodParam Required(string name, ParamType type, string? description = null)
        => new(name, type, description, null, false);

    public static MethodParam Defaulted(string name, ParamType type, object defaultValue, string? description = null)
        => new(name, type, description, JsonSerializer.SerializeToNode(defaultValue), false);

    public static MethodParam Optional(string name, ParamType type, string? description = null)
        => new(name, type, description, null, true);
}

// Bot: One method agents call: its tool description and parameters, and what runs it. Interruptible methods only wait,
// so a daemon restart cancels them and the client sends them again, rather than the restart waiting for them.
internal sealed record HarnessMethod(string Name, MethodAccess Access, string Description, IReadOnlyList<MethodParam> Params,
                                     Func<MethodCall, Task<object?>> Run)
{
    public bool ReadOnly      { get; init; }
    public bool Destructive   { get; init; }
    public bool Interruptible { get; init; }

    public CatalogMethod Describe() => new(Name, Description, InputSchema(), ReadOnly, Destructive);

    public void CheckGiven(JsonObject? parameters)
    {
        foreach (string given in parameters?.Select(p => p.Key) ?? [])
        {
            if (Params.All(p => p.Name != given))
                throw new HarnessException($"{Name} has no parameter '{given}'; it takes {(Params.Count == 0 ? "none" : string.Join(", ", Params.Select(p => p.Name)))}");
        }
    }

    private JsonObject InputSchema()
    {
        var properties = new JsonObject();
        foreach (MethodParam p in Params) properties[p.Name] = p.Schema();
        return new JsonObject
        {
            ["type"]       = "object",
            ["properties"] = properties,
            ["required"]   = new JsonArray(Params.Where(p => p.Required).Select(p => (JsonNode)p.Name).ToArray()),
        };
    }
}

// Bot: One call of a method: who made it, its parameters read with the method's declared defaults, and for a Drive
// method the lease it runs under.
internal sealed class MethodCall
{
    private readonly HarnessMethod _method;
    private readonly JsonObject?   _params;
    private readonly LeaseHolder?  _holder;

    public MethodCall(HarnessMethod method, string client, JsonObject? parameters, LeaseHolder? holder, CancellationToken ct)
    {
        _method = method;
        _params = parameters;
        _holder = holder;
        Client  = client;
        Ct      = ct;
    }

    public string            Client { get; }
    public CancellationToken Ct     { get; }
    public LeaseHolder       Holder => _holder ?? throw new InvalidOperationException($"{_method.Name} isn't a Drive method");
    public Checkout          Checkout => Holder.Checkout;

    public string    Str(string name)     => HarnessParams.Value<string>(Node(name), name);
    public string?   OptStr(string name)  => Node(name) is { } node ? HarnessParams.Value<string>(node, name) : null;
    public int       Int(string name)     => HarnessParams.Value<int>(Node(name), name);
    public int?      OptInt(string name)  => Node(name) is { } node ? HarnessParams.Value<int>(node, name) : null;
    public float     Float(string name)   => HarnessParams.Value<float>(Node(name), name);
    public double    Double(string name)  => HarnessParams.Value<double>(Node(name), name);
    public bool      Bool(string name)    => HarnessParams.Value<bool>(Node(name), name);
    public string[]? OptList(string name) => Node(name) is { } node ? HarnessParams.List(node, name).Select(n => HarnessParams.Value<string>(n, name)).ToArray() : null;
    public string[]  List(string name)    => OptList(name) ?? [];

    public uint Count(string name)
    {
        int count = Int(name);
        return count >= 0 ? (uint)count : throw new HarnessException($"parameter '{name}' can't be negative, got {count}");
    }

    private JsonNode? Node(string name)
    {
        MethodParam declared = _method.Params.FirstOrDefault(p => p.Name == name)
                            ?? throw new InvalidOperationException($"{_method.Name} reads undeclared parameter '{name}'");
        return _params?[name] ?? declared.Default;
    }
}
