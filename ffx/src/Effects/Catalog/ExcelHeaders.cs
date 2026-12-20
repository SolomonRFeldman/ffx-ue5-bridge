using System;

using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: The section headers of an Excel container FFX has loaded, which give the element indices it holds.
internal static unsafe class ExcelHeaders
{
    public static ReadOnlySpan<ExcelHeader> Of(byte* container)
    {
        ExcelProlog* prolog = (ExcelProlog*)container;
        return new ReadOnlySpan<ExcelHeader>(prolog + 1, prolog->header_count);
    }
}
