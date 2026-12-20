using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads the pause menu's command list (Items, Sphere Grid, ...) while it holds the cursor.
internal static unsafe class PauseMenuChoiceSource
{
    // Bot: PTR_FUN_00c5b2b0, the menu FUN_008aa780 registers as 1; FUN_008e0350, its fn_ctrl, reads input for the list in state 5.
    private const nint OffsetMenu         = 0x85B2B0;
    private const int  ListHoldsInput     = 5;

    // Bot: DAT_01871548, DAT_01871688 and DAT_01871568, the last holding 8 bytes per command with its id first.
    private const nint OffsetCursor    = 0x1471548;
    private const nint OffsetCount     = 0x1471688;
    private const nint OffsetCommands  = 0x1471568;
    private const int  CommandStride   = 8;

    private const int CommandNameRva = 0x4DDF80;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate byte* d_CommandName(int command);

    private static FhCallHandle<d_CommandName> CommandName => new(new FhCallLocation("FFX.exe", CommandNameRva));

    public static MenuChoice? Read()
    {
        TkMenu* menu = FhUtil.ptr_at<TkMenu>(OffsetMenu);
        if (menu->__0x18 == 0 || menu->state != ListHoldsInput) return null;

        var labels = new string[FhUtil.get_at<int>(OffsetCount)];
        for (int i = 0; i < labels.Length; i++)
        {
            int command = FhUtil.get_at<int>(OffsetCommands + i * CommandStride);
            labels[i] = FfxMenuText.Label(CommandName.fnptr!(command));
        }
        return new MenuChoice((byte)MenuWindow.PauseCommands, (byte)FhUtil.get_at<int>(OffsetCursor), labels);
    }
}
