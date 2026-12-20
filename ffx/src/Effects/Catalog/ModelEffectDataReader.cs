using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: Reads the numbers in an effect file, from the files FFX takes them from: a model's own is its CHRDATA's
// section 10 to the file's end (FUN_00825ee0, copied by FUN_00825760 as "[name]EffectData" and set as chr+0x4C
// by FUN_00793670); a weapon data file's (battle/wep: a party member's weapon look, or CD module 0x2B for battle
// characters 7-17) is its section 2 (FUN_00784000); battle common's is CD module 0x0D's file 7, whole
// (FUN_0079e6a0).
internal static unsafe class ModelEffectDataReader
{
    private const int ChrDataSectionCount = 0x04;
    private const int ChrDataSections     = 0x10;
    private const int ChrDataSectionSize  = 0x08;
    private const int EffectDataSection   = 10;

    private const int WeaponEffectDataOffset = 8;

    private const int BattleCommonModule = 0x0D;
    private const int BattleCommonFile   = 7;

    // Bot: Empty when the model has none.
    public static List<EffectProgram> OfModel(ushort modelId)
    {
        (int module, int index) = ModelFileTable.ChrDataFileOf(modelId);
        return Read(CdFiles.Path(module, index), (file, length) => SectionOffset(file, length, EffectDataSection)) ?? [];
    }

    // Bot: Null when the file is absent or has no effect data, which FFX tells apart from an empty one.
    public static List<EffectProgram>? OfWeaponFile(string path) =>
        Read(path, (file, length) => length >= WeaponEffectDataOffset + sizeof(int) && *(int*)(file + WeaponEffectDataOffset) is int offset and not 0 ? offset : null);

    public static List<EffectProgram> OfBattleCommon() => Read(CdFiles.Path(BattleCommonModule, BattleCommonFile), (_, _) => 0) ?? [];

    private static List<EffectProgram>? Read(string path, EffectDataOffsetOf offsetOf)
    {
        byte* file = CdFiles.Read(path, out int length);
        if (file == null) return null;
        try
        {
            int? offset = offsetOf(file, length);
            return offset is not int start || start < 0 || start >= length ? null : EffectProgramTable.Read(file + start, length - start);
        }
        finally
        {
            NativeMemory.AlignedFree(file);
        }
    }

    // Bot: Null when the file has no effect data.
    private delegate int? EffectDataOffsetOf(byte* file, int length);

    private static int? SectionOffset(byte* chrData, int length, int section)
    {
        int record = ChrDataSections + section * ChrDataSectionSize;
        if (record + sizeof(int) > length || *(int*)(chrData + ChrDataSectionCount) <= section) return null;
        int offset = *(int*)(chrData + record);
        return offset == 0 ? null : offset;
    }
}
