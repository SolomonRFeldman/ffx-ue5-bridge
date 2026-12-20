using System;
using System.Numerics;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: One hit FFX applied to a target (FUN_0078f060), from the target's hit record entry, which FUN_0078e630
// fills as it computes the hit: Outcome entry +1 (FUN_0078c640: 0 landed, 1 missed, 2 immune; FFX shows popup 3 or 4
// for 1 and 2), DamageMask entry +0x18 (bits 0-2 which of Hp, Mp and Ctb it applies, 0x20 halved by Shell, 0x40
// halved by Protect, 0x100 critical), and the amounts (+0x20, +0x24, +0x28; a negative one heals).
internal readonly record struct BattleEffectHit(byte Target, sbyte Outcome, ushort DamageMask, int Hp, int Mp, int Ctb);

// Bot: A battle character an effect involves: where FFX draws it, its equipped weapon look (a party member's,
// chr/wep/wNNN; NoWeapon otherwise), that weapon's elements, its body as FFX's effects see it, where it stands in
// formation and who killed it.
internal readonly record struct BattleCharacter(BattleParticipant Participant, ushort WeaponModel, ElementFlags WeaponElements, BattleCharacterBody Body,
                                                BattleCharacterHome Home, BattleCharacterDeath Death)
{
    public const ushort NoWeapon = 0xFFFF;
}

// Bot: Where a battle character returns to: FUN_007948e0, the home position magic DLLs read through api 0x84C (its
// formation slot in the battle map's positions, or its scripted override, raised by its hover height), in render space.
internal readonly record struct BattleCharacterHome(bool Known, Vector3 Position)
{
    public static readonly BattleCharacterHome Unknown = new(false, Vector3.Zero);
}

// Bot: Who killed a dead battle character: FUN_0078c740, its death, sets chr+0xDCC, the killer chr+0xDEE and, when
// the killing damage passed its overkill threshold, chr+0xF5F (FFX's "Overkill" popup); FUN_0078d530 clears that on
// revival. KilledBy is null while it lives.
internal readonly record struct BattleCharacterDeath(byte? KilledBy, bool Overkilled)
{
    public static readonly BattleCharacterDeath Alive = new(null, false);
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
            return new BattleCharacter(BattleParticipantReader.Read(chr), BattleCharacter.NoWeapon, ElementFlags.NONE, BattleCharacterBody.None,
                                       BattleCharacterHome.Unknown, BattleCharacterDeath.Alive);

        Chr* character = characters + chr;
        return new BattleCharacter(BattleParticipantReader.Read(chr), WeaponOf(character), character->ram.elem_wpn,
                                   BattleCharacterBodyReader.Read(chr, character), BattleCharacterHomeReader.Read(chr),
                                   BattleCharacterDeathReader.Read(character));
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

    private static readonly CachedCall<d_ChrLength> Height = CachedCall<d_ChrLength>.InFfx(HeightRva);
    private static readonly CachedCall<d_ChrLength> Width  = CachedCall<d_ChrLength>.InFfx(WidthRva);
    private static readonly CachedCall<d_Ground>    Ground = CachedCall<d_Ground>.InFfx(GroundRva);

    public static BattleCharacterBody Read(byte chr, Chr* character)
    {
        float height = Height.Function(chr);
        float width  = Width.Function(chr);
        nint  actor  = FhUtil.get_at<nint>(EtActorsRva + chr * nint.Size);
        sbyte ground = actor == 0 ? BattleCharacterBody.NoGround : (sbyte)Ground.Function(actor);
        return new BattleCharacterBody(height, width, Math.Max(height, width) / SizeBaseline, character->flying,
                                       *(float*)((byte*)character + ChrHoverHeight), ground);
    }
}

internal static unsafe class BattleCharacterHomeReader
{
    private const nint HomeRva = 0x3948E0;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_Home(int chr, Vector4* position);

    private static readonly CachedCall<d_Home> Home = CachedCall<d_Home>.InFfx(HomeRva);

    public static BattleCharacterHome Read(byte chr)
    {
        Vector4 position;
        return Home.Function(chr, &position) == 0
            ? BattleCharacterHome.Unknown
            : new BattleCharacterHome(true, RenderSpace.FromField(position));
    }
}

internal static unsafe class BattleCharacterDeathReader
{
    private const int ChrDead       = 0xDCC;
    private const int ChrKilledBy   = 0xDEE;
    private const int ChrOverkilled = 0xF5F;

    public static BattleCharacterDeath Read(Chr* character)
    {
        byte* bytes = (byte*)character;
        return bytes[ChrDead] == 0
            ? BattleCharacterDeath.Alive
            : new BattleCharacterDeath(bytes[ChrKilledBy], bytes[ChrOverkilled] != 0);
    }
}
