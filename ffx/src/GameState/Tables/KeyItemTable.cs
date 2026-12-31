using System;
using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads the key items (kernel important), which FUN_007908c0 loads as FFX starts.
internal static unsafe class KeyItemTable
{
    public const nint PointerRva = 0xD334C0;

    // Bot: As FFX's chests and battle rewards number them.
    public const int IdKind = 0xA000;

    public static List<KeyItemRow> Read()
    {
        List<KeyItemRow> rows = [];
        nint table = FhUtil.get_at<nint>(PointerRva);
        foreach (ExcelHeader header in ExcelHeaders.Of((byte*)table))
            for (int index = header.index_first; index <= header.index_last; index++)
            {
                int text;
                var item = (KeyItem*)FfxCall.MsGetExcelData.fnptr!(index, table, &text);
                rows.Add(new KeyItemRow(
                    IdKind | index,
                    FfxMenuText.Label((byte*)text + item->name.standard.text_offset),
                    FfxMenuText.Lines((byte*)text + item->help.standard.text_offset)));
            }
        return rows;
    }
}
