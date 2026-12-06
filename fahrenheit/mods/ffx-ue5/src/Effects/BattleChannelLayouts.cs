using System.Collections.Generic;
using System.Numerics;

namespace FfxUe5;

// Bot: A battle character as the plugin's FFXBattleCharacterLayout reads it, Stride bytes: involved u8 (1 when the
// channel's effects involve it this update), pad, weapon look u16 (0xFFFF for none), weapon elements u8, flying u8,
// ground i8 (-1 for none), pad, its participant at +8, then its body (BattleCharacterBody): height, width, size scale
// and hover height, f32 each; then has-home u8, killed-by u8 (0xFF while alive), overkilled u8, pad, and its home
// position (render space, 3 x f32). A channel writes one per chr.
internal static class BattleCharacterLayout
{
    public const int Stride = Home + 12;

    private const int  Involved    = 0;
    private const int  Weapon      = 2;
    private const int  Elements    = 4;
    private const int  Flying      = 5;
    private const int  Ground      = 6;
    private const int  Participant = 8;
    private const int  Body        = Participant + BattleParticipantLayout.Stride;
    private const int  HasHome     = Body + 16;
    private const int  KilledBy    = HasHome + 1;
    private const int  Overkilled  = HasHome + 2;
    private const int  Home        = HasHome + 4;
    private const byte NoKiller    = 0xFF;

    public static void WriteAll(SharedMemoryChannel channel, int at, IReadOnlyDictionary<byte, BattleCharacter> characters)
    {
        for (int chr = 0; chr < BattleParticipantReader.ChrCount; chr++)
            Write(channel, at + chr * Stride, characters.TryGetValue((byte)chr, out BattleCharacter character) ? character : null);
    }

    private static void Write(SharedMemoryChannel channel, int at, BattleCharacter? character)
    {
        channel.WriteByte(at + Involved, character.HasValue ? (byte)1 : (byte)0);
        if (character is not BattleCharacter involved) return;

        channel.WriteUInt16(at + Weapon, involved.WeaponModel);
        channel.WriteByte(at + Elements, (byte)involved.WeaponElements);
        channel.WriteByte(at + Flying, involved.Body.Flying ? (byte)1 : (byte)0);
        channel.WriteByte(at + Ground, (byte)involved.Body.Ground);
        BattleParticipantLayout.Write(channel, at + Participant, involved.Participant);

        float height = involved.Body.Height, width = involved.Body.Width, scale = involved.Body.SizeScale, hover = involved.Body.HoverHeight;
        channel.WriteStruct(at + Body + 0, ref height);
        channel.WriteStruct(at + Body + 4, ref width);
        channel.WriteStruct(at + Body + 8, ref scale);
        channel.WriteStruct(at + Body + 12, ref hover);

        Vector3 home = involved.Home.Position;
        channel.WriteByte(at + HasHome, involved.Home.Known ? (byte)1 : (byte)0);
        channel.WriteByte(at + KilledBy, involved.Death.KilledBy ?? NoKiller);
        channel.WriteByte(at + Overkilled, involved.Death.Overkilled ? (byte)1 : (byte)0);
        channel.WriteStruct(at + Home, ref home);
    }
}

// Bot: An effect's hits as the plugin's FFXEffectHitLayout reads them, Size bytes: the count u32, then the newest
// MaxHits, hit n at slot n % MaxHits (HitStride each: target chr u8, outcome i8, damage mask u16, hp i32, mp i32,
// ctb i32).
internal static class EffectHitLayout
{
    public const int Size = Hits + MaxHits * HitStride;

    private const int Count     = 0;
    private const int Hits      = 4;
    private const int MaxHits   = 8;
    private const int HitStride = 16;

    public static void Write(SharedMemoryChannel channel, int at, IReadOnlyList<BattleEffectHit> hits)
    {
        channel.WriteUInt32(at + Count, (uint)hits.Count);
        for (int n = System.Math.Max(0, hits.Count - MaxHits); n < hits.Count; n++)
        {
            BattleEffectHit hit = hits[n];
            int slot = at + Hits + n % MaxHits * HitStride;
            int hp = hit.Hp, mp = hit.Mp, ctb = hit.Ctb;
            channel.WriteByte(slot + 0, hit.Target);
            channel.WriteByte(slot + 1, (byte)hit.Outcome);
            channel.WriteUInt16(slot + 2, hit.DamageMask);
            channel.WriteStruct(slot + 4, ref hp);
            channel.WriteStruct(slot + 8, ref mp);
            channel.WriteStruct(slot + 12, ref ctb);
        }
    }
}

// Bot: The battle characters a channel's effects involve this update, by chr, each read once.
internal sealed class InvolvedCharacters
{
    private readonly Dictionary<byte, BattleCharacter> _byChr = new();

    public IReadOnlyDictionary<byte, BattleCharacter> ByChr => _byChr;

    public void Clear() => _byChr.Clear();

    public BattleCharacter Involve(byte chr)
    {
        if (!_byChr.TryGetValue(chr, out BattleCharacter character)) _byChr[chr] = character = BattleCharacterReader.Read(chr);
        return character;
    }
}
