using System.IO;
using System.Linq;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

/// <summary>
///     Bot: Holds FFX's key bindings at the ones UE5's settings send, over FFX's defaults, and publishes FFX's binding rows
///     for UE5's menu once FFX's config and text are loaded.
/// </summary>
[FhLoad(FhGameId.FFX)]
public sealed class KeyBindingsModule : FhModule
{
    private const string Channel = "ffx.key-bindings";

    private readonly StateSender<KeyBindingRows> _rows = Ue5Channels.SendState<KeyBindingRows>(Channel);
    private readonly StateReceiver<KeyBindings>   _set  = Ue5Channels.ReceiveState<KeyBindings>(Channel);
    private readonly FfxKeyBindings               _bindings = new();

    private bool _loaded;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(_ => FollowLoading());
        _set.Changed += Apply;
        return true;
    }

    private void FollowLoading()
    {
        if (_loaded || !_bindings.IsReady) return;

        _loaded = true;
        PublishRows();
        Apply();
    }

    private void PublishRows()
    {
        KeyBindingRow[] rows = [.. _bindings.ReadRows()];
        foreach (KeyBindingRow row in rows.Where(row => row.Label.Length == 0))
            _logger.Error($"[key-bindings] FFX has no text for slot {row.Slots[0].Slot}'s row; UE5 shows it unnamed.");
        _rows.Set(new KeyBindingRows(rows));
    }

    private void Apply()
    {
        if (!_loaded || !_set.TryGet(out KeyBindings set)) return;

        _bindings.ResetToDefaults();
        foreach (KeyBinding binding in set.Bindings)
        {
            if (!_bindings.TrySet(binding.Slot, binding.Code))
                _logger.Error($"[key-bindings] UE5's settings bind slot {binding.Slot} to code {binding.Code:X}, which FFX can't bind there; it keeps FFX's default.");
        }
        _bindings.Rebuild();
    }
}
