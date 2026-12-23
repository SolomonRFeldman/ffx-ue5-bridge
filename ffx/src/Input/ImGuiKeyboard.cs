using System.Collections.Generic;
using System.Linq;

using Hexa.NET.ImGui;

namespace FfxUe5;

/// <summary>Bot: ImGui's key for each FFX keyboard code UE5 sends (FFXKeyboardCodes.cpp).</summary>
internal static class ImGuiKeyboard
{
    public const int LeftCtrl   = 0x75;
    public const int LeftShift  = 0x76;
    public const int LeftAlt    = 0x77;
    public const int RightCtrl  = 0x78;
    public const int RightShift = 0x79;
    public const int RightAlt   = 0x7A;

    public static readonly (int Code, ImGuiKey Key)[] Keys =
    [
        .. Run(0x1C, Enumerable.Range(0, 26).Select(i => ImGuiKey.A + i)),
        .. Run(0x36, Enumerable.Range(0, 9).Select(i => ImGuiKey.Key1 + i).Append(ImGuiKey.Key0)),
        .. Run(0x41, Enumerable.Range(0, 12).Select(i => ImGuiKey.F1 + i)),
        .. Run(0x4D,
        [
            ImGuiKey.Enter, ImGuiKey.Backspace, ImGuiKey.Tab, ImGuiKey.Space, ImGuiKey.Minus, ImGuiKey.Equal,
            ImGuiKey.LeftBracket, ImGuiKey.RightBracket, ImGuiKey.Backslash, ImGuiKey.Semicolon, ImGuiKey.Apostrophe,
            ImGuiKey.Comma, ImGuiKey.Period, ImGuiKey.Slash, ImGuiKey.LeftArrow, ImGuiKey.RightArrow, ImGuiKey.UpArrow,
            ImGuiKey.DownArrow, ImGuiKey.Home, ImGuiKey.End, ImGuiKey.PageUp, ImGuiKey.PageDown, ImGuiKey.Insert,
            ImGuiKey.Delete,
        ]),
        .. Run(0x65, Enumerable.Range(0, 9).Select(i => ImGuiKey.Keypad1 + i).Append(ImGuiKey.Keypad0)),
        .. Run(0x6F, [ImGuiKey.KeypadDivide, ImGuiKey.KeypadMultiply, ImGuiKey.KeypadSubtract, ImGuiKey.KeypadAdd]),
        .. Run(0x74,
        [
            ImGuiKey.KeypadDecimal, ImGuiKey.LeftCtrl, ImGuiKey.LeftShift, ImGuiKey.LeftAlt, ImGuiKey.RightCtrl,
            ImGuiKey.RightShift, ImGuiKey.RightAlt, ImGuiKey.GraveAccent,
        ]),
    ];

    private static IEnumerable<(int, ImGuiKey)> Run(int firstCode, IEnumerable<ImGuiKey> keys)
        => keys.Select((key, i) => (firstCode + i, key));
}
