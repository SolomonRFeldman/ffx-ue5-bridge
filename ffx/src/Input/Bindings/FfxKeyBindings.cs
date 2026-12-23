using System;
using System.Collections.Generic;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

public enum FfxBindingDevice : byte
{
    Keyboard = 0,
    Pad      = 1,
}

/// <summary>Bot: One action on FFX's Esc menu's keyboard or controller page, with its binding slots (a second only on the keyboard page).</summary>
public readonly record struct FfxBindingRow(FfxBindingDevice Device, int Slot, int SecondSlot, string Label)
{
    public const int NoSlot = -1;
}

/// <summary>
///     Bot: FFX's key bindings, as its Esc menu's keyboard and controller pages show and edit them: a code per slot in its
///     config (keyboard codes 0x1C.., pad semantics 0x0B..), turned into the input manager's binding table on rebuild.
///     UE5 owns them: they start at the game's defaults (<see cref="ForcedGameSettings"/>) and never reach GameSetting.ini.
///     Game thread only.
/// </summary>
internal sealed unsafe class FfxKeyBindings
{
    // Bot: DAT_022fb504, FFX's config; its binding slots are ints from +0x60.
    private const nint OffsetConfig        = 0x1EFB504;
    private const int  ConfigBindingsStart = 0x60;

    // Bot: DAT_00c8a538, FFX's default slots (FUN_00402be0).
    private const nint OffsetDefaults = 0x88A538;

    // Bot: The keyboard page's rows (DAT_00c399ec, FUN_00700da0): {slot, second slot, text id, -} x 23.
    private const nint OffsetKeyboardRows = 0x8399EC;
    private const int  KeyboardRowCount   = 23;
    private const int  KeyboardRowSize    = 16;

    // Bot: The controller page's rows (DAT_00c39ebc, FUN_00701e60): {slot, text id, -} x 14.
    private const nint OffsetPadRows = 0x839EBC;
    private const int  PadRowCount   = 14;
    private const int  PadRowSize    = 12;

    // Bot: DAT_00c8abe0 and DAT_00c8a680, FFX's key and pad button names by code: a code is bindable when named.
    private const nint OffsetKeyNames  = 0x88ABE0;
    private const nint OffsetPadNames  = 0x88A680;
    private const int  NamedCodeCount  = 0x80;

    // Bot: FFX's Esc menu key editor reserves Escape for cancelling an edit; it is never bound.
    private const int EscapeCode = 0x40;

    // Bot: FUN_006315c0, fastcall on the input manager (DAT_00ccb170): rebuilds its binding table from the config.
    private const nint OffsetRebuildBindingTable = 0x2315C0;
    private const nint OffsetInputManager        = 0x8CB170;

    // Bot: FUN_006412f0, cdecl (id, buffer, size): FFX's UTF-8 menu text for an id.
    private const nint OffsetMenuText = 0x2412F0;
    private const int  MenuTextSize   = 0x100;

    private readonly Dictionary<int, (FfxBindingDevice Device, bool IsSecond)> _slots = [];

    public FfxKeyBindings()
    {
        foreach ((int slot, int secondSlot, _, FfxBindingDevice device) in RowTables())
        {
            _slots[slot] = (device, false);
            if (secondSlot != FfxBindingRow.NoSlot) _slots[secondSlot] = (device, true);
        }
    }

    private int* Config => *(int**)FhUtil.ptr_at<byte>(OffsetConfig);

    public bool IsReady => Config != null;

    // Bot: Reads FFX's menu text, so only once its text is loaded.
    public IReadOnlyList<FfxBindingRow> ReadRows()
    {
        var rows = new List<FfxBindingRow>(KeyboardRowCount + PadRowCount);
        foreach ((int slot, int secondSlot, int textId, FfxBindingDevice device) in RowTables())
        {
            rows.Add(new FfxBindingRow(device, slot, secondSlot, MenuText(textId)));
        }
        return rows;
    }

    public static int Default(int slot) => ((int*)FhUtil.ptr_at<byte>(OffsetDefaults))[slot];

    // Bot: Every slot a page shows, as config ints (the config's index, FFX's default), for forcing as the config loads.
    public static List<(int ConfigIndex, int Value)> DefaultConfigValues()
    {
        var values = new List<(int, int)>();
        foreach ((int slot, int secondSlot, _, _) in RowTables())
        {
            values.Add((ConfigIndex(slot), Default(slot)));
            if (secondSlot != FfxBindingRow.NoSlot) values.Add((ConfigIndex(secondSlot), Default(secondSlot)));
        }
        return values;
    }

    public void ResetToDefaults()
    {
        foreach (int slot in _slots.Keys) Config[ConfigIndex(slot)] = Default(slot);
    }

    // Bot: False, unchanged, for a slot no page shows or a code FFX's own pages couldn't bind there. Only a second
    // keyboard slot takes 0, none.
    public bool TrySet(int slot, int code)
    {
        if (!_slots.TryGetValue(slot, out (FfxBindingDevice Device, bool IsSecond) shown)) return false;
        bool bindable = code == 0 ? shown.IsSecond
                      : shown.Device == FfxBindingDevice.Keyboard ? IsNamed(OffsetKeyNames, code) && code != EscapeCode
                      : IsNamed(OffsetPadNames, code);
        if (!bindable) return false;

        Config[ConfigIndex(slot)] = code;
        return true;
    }

    public void Rebuild()
    {
        // Bot: Fastcall with ECX alone, so thiscall with no stack arguments.
        ((delegate* unmanaged[Thiscall]<nint, void>)FhUtil.ptr_at<byte>(OffsetRebuildBindingTable))((nint)FhUtil.ptr_at<byte>(OffsetInputManager));
    }

    private static int ConfigIndex(int slot) => ConfigBindingsStart / sizeof(int) + slot;

    private static List<(int Slot, int SecondSlot, int TextId, FfxBindingDevice Device)> RowTables()
    {
        var rows = new List<(int, int, int, FfxBindingDevice)>(KeyboardRowCount + PadRowCount);
        for (int i = 0; i < KeyboardRowCount; i++)
        {
            int* row = (int*)FhUtil.ptr_at<byte>(OffsetKeyboardRows + i * KeyboardRowSize);
            rows.Add((row[0], row[1], row[2], FfxBindingDevice.Keyboard));
        }
        for (int i = 0; i < PadRowCount; i++)
        {
            int* row = (int*)FhUtil.ptr_at<byte>(OffsetPadRows + i * PadRowSize);
            rows.Add((row[0], FfxBindingRow.NoSlot, row[1], FfxBindingDevice.Pad));
        }
        return rows;
    }

    private static bool IsNamed(nint namesOffset, int code)
        => (uint)code < NamedCodeCount && ((nint*)FhUtil.ptr_at<byte>(namesOffset))[code] != 0;

    private static string MenuText(int textId)
    {
        byte* text = stackalloc byte[MenuTextSize];
        new Span<byte>(text, MenuTextSize).Clear();
        ((delegate* unmanaged[Cdecl]<int, byte*, int, void>)FhUtil.ptr_at<byte>(OffsetMenuText))(textId, text, MenuTextSize);
        var bytes = new ReadOnlySpan<byte>(text, MenuTextSize);
        int end = bytes.IndexOf((byte)0);
        return Encoding.UTF8.GetString(end < 0 ? bytes : bytes[..end]).Trim();
    }
}
