using System;

namespace FfxUe5;

// Bot: What FFX plays a battle effect as. Hit: the number FFX plays from a character's own effect data when it hits
// (chr+0xE0E, 8 unless its battle script changes it). Trail: the weapon trail FUN_007fc9b0 starts, whatever its
// number. Number: anything else, known only by its number.
internal enum BattleEffectRole : byte
{
    Number = 0,
    Hit    = 1,
    Trail  = 2,
}

// Bot: A battle effect's identity: Source is the model whose own effect data it comes from (a party member's is
// their weapon's, since their effect data is the weapon file's), or BattleCommon. Packed into one int as the
// suppression set and the ownership map carry it: Source << 16 | Role << 12 | EffNo (12 bits). The plugin's
// FFXBattleEffectKey packs rule keys the same way, with EffNo 0 in a role key.
internal readonly record struct BattleEffectKey(ushort Source, BattleEffectRole Role, int EffNo)
{
    public const ushort BattleCommon = 0xFFFF;
    public const int    MaxRuleKeys  = 2;

    public int Packed => Pack(Source, Role, EffNo);

    public static int Pack(ushort source, BattleEffectRole role, int effNo) => source << 16 | (int)role << 12 | (effNo & 0xFFF);

    public static BattleEffectKey Unpack(int packed) => new((ushort)(packed >>> 16), (BattleEffectRole)(packed >> 12 & 0xF), packed & 0xFFF);

    // Bot: The rule keys that cover this effect: its number on its source, then its role on its source when it has one.
    public int RuleKeys(Span<int> keys)
    {
        int count = 0;
        keys[count++] = Pack(Source, BattleEffectRole.Number, EffNo);
        if (Source != BattleCommon && Role != BattleEffectRole.Number) keys[count++] = Pack(Source, Role, 0);
        return count;
    }
}
