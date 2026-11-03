using System;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: One hit FFX applied to a target while a battle effect ran (FUN_0078f060, reached from ET op 0x22), from the
// target's hit record entry it applied: Reaction is the damage reaction FUN_0078ca20 plays (entry +0), Outcome
// entry +1 (1 and 2 make FFX show popup 3 or 4; what they are is not measured), DamageMask which of Hp, Mp and Ctb
// it applies (entry +0x18, bits 0-2), and the amounts (+0x20, +0x24, +0x28).
internal readonly record struct BattleEffectHit(byte Target, sbyte Reaction, sbyte Outcome, ushort DamageMask, int Hp, int Mp, int Ctb);

// Bot: A battle character an effect involves: where FFX draws it, its equipped weapon look (a party member's,
// chr/wep/wNNN; NoWeapon otherwise), that weapon's elements, and its body as FFX's effects see it.
internal readonly record struct BattleCharacter(BattleParticipant Participant, ushort WeaponModel, ElementFlags WeaponElements, BattleCharacterBody Body)
{
    public const ushort NoWeapon = 0xFFFF;
}

// Bot: A battle character's body as FFX's effect instructions read it. Height and Width in FFX units; SizeScale the
// larger over 18, by which ET ops scale an effect to its character (FUN_00800c10); Flying, which op 0xA2 branches on
// and which keeps FFX from raising the character's centre by half its height; HoverHeight, which FFX adds to its
// formation position's y (field space, y down); Ground, op 0xD4's ground id under its model, 0-9, or NoGround.
internal readonly record struct BattleCharacterBody(float Height, float Width, float SizeScale, bool Flying, float HoverHeight, sbyte Ground)
{
    public const sbyte NoGround = -1;
    public static readonly BattleCharacterBody None = new(0, 0, 0, false, 0, NoGround);
}

// Bot: Who a battle effect is for: its attacker (null when it has none) and its targets in FFX's order.
internal readonly record struct BattleEffectOwner(byte? Attacker, byte[] Targets)
{
    public static readonly BattleEffectOwner None = new(null, []);
}

// Bot: Reads an ET unit's owner slot: unit +0x14 indexes the table at 0x012A4100 (0x20 bytes each, filled by
// FUN_007feba0 on the owner key's first use): +0x00 the owner key, +0x08 the target count, +0x10 up to 8 targets
// (the attacker's command targets, front line first; a multi-hit number lists a target once per hit), +0x18 the
// attacker. A negative key (no command) gets chr 0 for both, so it has neither here.
internal static unsafe class BattleEffectOwnerReader
{
    private const nint SlotTableRva  = 0xEA4100;
    private const int  SlotStride    = 0x20;
    private const int  SlotCount     = 0x200;
    private const int  UnitSlot      = 0x14;
    private const int  SlotKey       = 0x00;
    private const int  SlotTargets   = 0x10;
    private const int  SlotTargetCount = 0x08;
    private const int  SlotAttacker  = 0x18;
    private const int  MaxTargets    = 8;

    public static BattleEffectOwner Read(nint unit)
    {
        ushort slotIndex = *(ushort*)(unit + UnitSlot);
        if (slotIndex >= SlotCount) return BattleEffectOwner.None;

        byte* slot = FhUtil.ptr_at<byte>(SlotTableRva + slotIndex * SlotStride);
        if (*(int*)(slot + SlotKey) < 0) return BattleEffectOwner.None;

        int count = Math.Min((int)slot[SlotTargetCount], MaxTargets);
        var targets = new byte[count];
        for (int i = 0; i < count; i++) targets[i] = slot[SlotTargets + i];
        return new BattleEffectOwner(slot[SlotAttacker], targets);
    }
}

// Bot: Reads a battle character with its weapon look: a party member's is their save equipment's model (kind 4,
// chr/wep/wNNN) at their equipped weapon's inventory index; its elements are ChrRam elem_wpn (chr+0x5D9).
internal static unsafe class BattleCharacterReader
{
    private const int PartyModelKind  = 0;
    private const int WeaponModelKind = 4;

    public static BattleCharacter Read(byte chr)
    {
        Chr* characters = Globals.Battle.player_characters;
        if (characters == null || chr >= BattleParticipantReader.ChrCount)
            return new BattleCharacter(BattleParticipantReader.Read(chr), BattleCharacter.NoWeapon, ElementFlags.NONE, BattleCharacterBody.None);

        Chr* character = characters + chr;
        return new BattleCharacter(BattleParticipantReader.Read(chr), WeaponOf(character), character->ram.elem_wpn,
                                   BattleCharacterBodyReader.Read(chr, character));
    }

    public static ushort WeaponOf(Chr* character)
    {
        if ((ushort)character->model_id >> 12 != PartyModelKind) return BattleCharacter.NoWeapon;
        ushort weapon = Globals.save_data->equipment[character->ram.wpn_inv_idx].model_id;
        return weapon >> 12 == WeaponModelKind ? weapon : BattleCharacter.NoWeapon;
    }
}

// Bot: Reads a battle character's body through FFX's own functions: height FUN_007950f0 (the model's height factor
// times chr+0x3A4) and width FUN_00795a20 (chr+0x4E4 times chr+0x3A8), both 0 without a model; flying chr+0x505;
// hover height chr+0x534; the ground id FUN_0083d7e0 of the character's entry in ET's actor table (DAT_012a8100),
// as op 0xD4 reads it for the character an effect unit is drawn on.
internal static unsafe class BattleCharacterBodyReader
{
    private const nint HeightRva     = 0x3950F0;
    private const nint WidthRva      = 0x395A20;
    private const nint GroundRva     = 0x43D7E0;
    private const nint EtActorsRva   = 0xEA8100;
    private const int  ChrHoverHeight = 0x534;
    private const float SizeBaseline = 18.0f;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate float d_ChrLength(int chr);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate uint d_Ground(nint actor);

    private static FhCallHandle<d_ChrLength> Height => new(new FhCallLocation("FFX.exe", HeightRva));
    private static FhCallHandle<d_ChrLength> Width  => new(new FhCallLocation("FFX.exe", WidthRva));
    private static FhCallHandle<d_Ground>    Ground => new(new FhCallLocation("FFX.exe", GroundRva));

    // Bot: Resolved on first use: an FhCallHandle resolves its address and takes Fahrenheit's call-table lock each
    // time one is made, which costs more than these per-frame calls. A hook's next link is fixed once installed.
    private static d_ChrLength? _height;
    private static d_ChrLength? _width;
    private static d_Ground? _ground;

    public static BattleCharacterBody Read(byte chr, Chr* character)
    {
        float height = (_height ??= Height.fnptr!)(chr);
        float width  = (_width ??= Width.fnptr!)(chr);
        nint  actor  = FhUtil.get_at<nint>(EtActorsRva + chr * nint.Size);
        sbyte ground = actor == 0 ? BattleCharacterBody.NoGround : (sbyte)(_ground ??= Ground.fnptr!)(actor);
        return new BattleCharacterBody(height, width, Math.Max(height, width) / SizeBaseline, character->flying,
                                       *(float*)((byte*)character + ChrHoverHeight), ground);
    }
}
