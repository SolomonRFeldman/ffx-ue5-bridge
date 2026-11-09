using System;
using System.Collections.Generic;

using Fahrenheit;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: A battle character after the seven party members (Seymour, then the aeons): its FFX name, the model
// FFX gives it, and the file whose section 2 is its effect data when that file has one.
internal sealed record SummonedCharacter(int Chr, string Name, ushort ModelId, string EffectFile);

// Bot: Reads battle characters 7-17. FUN_0079a440 gives each the model at DAT_00c423a0[chr]; FUN_00784120 loads
// CD module 0x2B's file chr - 7 as its "wep_data", whose section 2 FUN_00784000 makes its effect data (chr+0x4C).
// When that file has none, FUN_00793670 uses its model's own effect data instead.
internal static unsafe class SummonedCharacterReader
{
    private const nint ModelTableRva    = 0x8423A0;
    private const int  FirstChr         = 7;
    private const int  LastChr          = 17;
    private const int  EffectFileModule = 0x2B;

    public static List<SummonedCharacter> Read()
    {
        var characters = new List<SummonedCharacter>();
        for (int chr = FirstChr; chr <= LastChr; chr++)
        {
            byte* name = FfxCall.TOGetSaveChrName.fnptr!(chr);
            if (name == null) throw new InvalidOperationException($"FFX has no name for battle character {chr}");

            ushort model = (ushort)FhUtil.get_at<int>(ModelTableRva + chr * sizeof(int));
            characters.Add(new SummonedCharacter(chr, FfxMenuText.Label(name), model, CdFiles.Path(EffectFileModule, chr - FirstChr)));
        }
        return characters;
    }
}
