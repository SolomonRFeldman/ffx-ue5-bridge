using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads the save and load screen, an Iggy Flash UI. FFX sends the rows to Flash once when the list opens, from
// buffers each row overwrites, so they're captured at those calls; its screen state and cursors stay in globals.
internal sealed unsafe class SaveScreenList
{
    // Bot: DAT_00ce72e8, the state FUN_006f0950 dispatches on.
    private const nint OffsetState     = 0x8E72E8;
    private const nint OffsetListTop   = 0x8E72EC; // Bot: first row on screen
    private const nint OffsetListRow   = 0x8E72F0; // Bot: cursor within the rows on screen

    // Bot: DAT_00ce7300, per FUN_006effa0: 1 confirms. FFX's popup starts on its second button and changeSelectedBtn
    // moves to the first when this starts at 1, so 1 is the first button.
    private const nint OffsetConfirmChoice = 0x8E7300;

    // Bot: Buffers FUN_00702ef0 fills with the popup's button labels (text 0x204, 0x205), and FUN_00702be0 with the new save row's.
    private const nint OffsetFirstButton  = 0x8EB8A0;
    private const nint OffsetSecondButton = 0x8EBAA0;
    private const nint OffsetNewSaveLabel = 0x8EBFA0;

    private const int FillRowsRva   = 0x2F0C60;
    private const int AddSaveRowRva = 0x302D90;
    private const int AddNewRowRva  = 0x302BE0;

    private static readonly int[] ListStates    = [2, 0xC, 0x16];
    private static readonly int[] ConfirmStates = [3, 0xD, 0x17];

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_FillRows(int first, int end);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_AddSaveRow(int row, byte* slot, byte* location, byte* date, byte* name, byte* playTime,
                                       byte* partyIcon1, byte* partyIcon2, byte* partyIcon3, byte* mapImage, int flag);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_AddNewRow();

    private static FhCallHandle<d_FillRows>   FillRows   => new(new FhCallLocation("FFX.exe", FillRowsRva));
    private static FhCallHandle<d_AddSaveRow> AddSaveRow => new(new FhCallLocation("FFX.exe", AddSaveRowRva));
    private static FhCallHandle<d_AddNewRow>  AddNewRow  => new(new FhCallLocation("FFX.exe", AddNewRowRva));

    // Bot: Which thread runs the save screen isn't measured, and the snapshot reads these from the game loop.
    private readonly Lock         _rowsLock = new();
    private readonly List<string> _rows     = [];

    // Bot: 0 while no save or load screen is up.
    public bool IsOpen => FhUtil.get_at<int>(OffsetState) != 0;

    public void Install(FhModule owner, FhLogger logger)
    {
        if (!FillRows.hook(owner, h_fill_rows)
            || !AddSaveRow.hook(owner, h_add_save_row)
            || !AddNewRow.hook(owner, h_add_new_row))
            logger.Error("[menu] save screen hooks failed: the menu subsystem won't cover the save list");
    }

    public MenuList? Read()
    {
        int state = FhUtil.get_at<int>(OffsetState);

        if (Array.IndexOf(ListStates, state) >= 0)
        {
            string[] rows = ReadRows();
            int cursor = FhUtil.get_at<int>(OffsetListTop) + FhUtil.get_at<int>(OffsetListRow);
            return rows.Length == 0 ? null : new MenuList(MenuListKind.SaveList, cursor, rows);
        }

        if (Array.IndexOf(ConfirmStates, state) >= 0)
        {
            int cursor = FhUtil.get_at<int>(OffsetConfirmChoice) == 1 ? 0 : 1;
            return new MenuList(MenuListKind.SaveConfirm, cursor,
                                  [ReadUtf8(FhUtil.ptr_at<byte>(OffsetFirstButton)), ReadUtf8(FhUtil.ptr_at<byte>(OffsetSecondButton))]);
        }

        return null;
    }

    private string[] ReadRows()
    {
        lock (_rowsLock) return _rows.ToArray();
    }

    private void AddRow(string label)
    {
        lock (_rowsLock) _rows.Add(label);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_fill_rows(int first, int end)
    {
        lock (_rowsLock) _rows.Clear();
        FillRows.chain_from(h_fill_rows).fnptr!(first, end);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_add_save_row(int row, byte* slot, byte* location, byte* date, byte* name, byte* playTime,
                                byte* partyIcon1, byte* partyIcon2, byte* partyIcon3, byte* mapImage, int flag)
    {
        AddRow($"{ReadUtf8(slot)}: {ReadUtf8(location)} | {ReadUtf8(date)} | {ReadUtf8(playTime)}");
        AddSaveRow.chain_from(h_add_save_row).fnptr!(row, slot, location, date, name, playTime,
                                                     partyIcon1, partyIcon2, partyIcon3, mapImage, flag);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_add_new_row()
    {
        AddNewRow.chain_from(h_add_new_row).fnptr!();
        AddRow(ReadUtf8(FhUtil.ptr_at<byte>(OffsetNewSaveLabel)));
    }

    private static string ReadUtf8(byte* text) => Marshal.PtrToStringUTF8((nint)text) ?? "";
}
