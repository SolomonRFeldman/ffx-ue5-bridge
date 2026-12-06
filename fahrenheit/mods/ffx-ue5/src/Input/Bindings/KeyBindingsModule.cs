using System.Collections.Generic;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

/// <summary>
///     Bot: Holds FFX's key bindings at the ones UE5's settings send through <see cref="KeyBindingsChannel"/>, over FFX's
///     defaults, and publishes FFX's binding rows for UE5's menu once FFX's config and text are loaded.
/// </summary>
[FhLoad(FhGameId.FFX)]
public sealed class KeyBindingsModule : FhModule
{
    private readonly KeyBindingsChannel _channel  = new();
    private readonly FfxKeyBindings     _bindings = new();

    private bool _published;
    private uint _appliedVersion;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel.Open(_logger);
        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(_ => Follow());
        return true;
    }

    private void Follow()
    {
        if (!_channel.IsOpen || !_bindings.IsReady) return;

        if (!_published)
        {
            IReadOnlyList<FfxBindingRow> rows = _bindings.ReadRows();
            foreach (FfxBindingRow row in rows)
                if (row.Label.Length == 0) _logger.Error($"[key-bindings] FFX has no text for slot {row.Slot}'s row; UE5 shows it unnamed.");
            _channel.Publish(rows, _logger);
            _published = true;
        }

        if (!_channel.TryReadBindings(_appliedVersion, out uint version, out List<KeyBindingsChannel.Binding> bindings)) return;

        _bindings.ResetToDefaults();
        foreach (KeyBindingsChannel.Binding binding in bindings)
        {
            if (!_bindings.TrySet(binding.Slot, binding.Code))
                _logger.Error($"[key-bindings] UE5's settings bind slot {binding.Slot} to code {binding.Code:X}, which FFX can't bind there; it keeps FFX's default.");
        }
        _bindings.Rebuild();
        _appliedVersion = version;
    }
}
