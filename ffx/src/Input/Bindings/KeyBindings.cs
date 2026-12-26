namespace FfxUe5;

// Bot: The channel ffx.key-bindings to UE5, read as FFXKeyBindingsSubsystem.h's structs: the actions on FFX's Esc menu's
// keyboard and controller pages, each with its binding slots (a second only on the keyboard page) in FFX's own words.
internal readonly record struct KeyBindingRows(KeyBindingRow[] Rows);
internal readonly record struct KeyBindingRow(FfxBindingDevice Device, KeyBindingSlot[] Slots, string Label);
internal readonly record struct KeyBindingSlot(int Slot, int DefaultCode);

// Bot: The channel ffx.key-bindings from UE5: the bindings its settings hold where they differ from FFX's defaults.
internal readonly record struct KeyBindings(KeyBinding[] Bindings);
internal readonly record struct KeyBinding(int Slot, int Code);
