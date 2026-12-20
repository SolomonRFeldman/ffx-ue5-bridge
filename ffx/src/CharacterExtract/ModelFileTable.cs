using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: FFX's own list of every model, loaded at boot (FUN_0082a5f0) as one table per kind: an s16
// count, then each model's number. A model's files sit in its kind's CD module, 5 per model in table
// order (FUN_0082a640): +0 CHRDATA, then its MGRPs at +1 + group (FUN_0082a4c0).
internal static unsafe class ModelFileTable
{
    public const int KindCount  = 7;
    public const int GroupCount = FilesPerModel - 1;

    private const nint TablesRva       = 0xEFFAB8;
    private const nint KindModulesRva  = 0x849660;
    private const int  FilesPerModel   = 5;
    private const int  ChrDataOffset     = 0;
    private const int  FirstMotionOffset = 1;

    // Bot: Empty while FFX has not loaded the kind's table.
    public static List<ushort> ModelIds(int kind)
    {
        List<ushort> ids = new();

        short* table = Table(kind);
        if (table == null) return ids;

        for (int i = 0; i < table[0]; i++) ids.Add((ushort)(kind << 12 | (ushort)table[1 + i]));
        return ids;
    }

    public static (int Module, int Index) ChrDataFileOf(ushort modelId) => FileOf(modelId, ChrDataOffset);

    public static (int Module, int Index) MotionFileOf(ushort modelId, int group) => FileOf(modelId, FirstMotionOffset + group);

    private static (int Module, int Index) FileOf(ushort modelId, int offset)
    {
        int    kind  = modelId >> 12;
        short* table = Table(kind);

        int position = 0;
        while (table[1 + position] != (modelId & 0xFFF)) position++;

        return (FhUtil.ptr_at<short>(KindModulesRva)[kind], position * FilesPerModel + offset);
    }

    private static short* Table(int kind) => (short*)FhUtil.ptr_at<nint>(TablesRva)[kind];
}
