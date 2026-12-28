using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Each is its bit in FFX's ElementFlags.
internal enum FfxElement : byte { Fire = 1, Ice = 2, Thunder = 4, Water = 8, Holy = 16 }

// Bot: The first 25 in StatusMap's order, the rest in StatusExtraFlags's.
internal enum FfxStatus : byte
{
    Death, Zombie, Petrification, Poison, PowerBreak, MagicBreak, ArmorBreak, MentalBreak, Confusion, Berserk, Provoke, Threaten,
    Sleep, Silence, Darkness, Shell, Protect, Reflect, NulTide, NulBlaze, NulShock, NulFrost, Regen, Haste, Slow,
    Scan, DistillPower, DistillMana, DistillSpeed, DistillMove, DistillAbility, Shield, Boost, Eject, AutoLife, Curse, Defend, Guard, Sentinel, Doom,
}

// Bot: Chance is FFX's percentage, over 100 for one that gets past resistance. Turns is 0 for one that lasts.
internal readonly record struct StatusEffect(FfxStatus Status, int Chance, int Turns);

// Bot: Reads FFX's maps and flags of elements and statuses into lists of them.
internal static unsafe class FfxTerms
{
    private const FfxStatus FirstWithTurns = FfxStatus.Sleep;
    private const FfxStatus FirstExtra     = FfxStatus.Scan;
    private const int       ExtraChance    = 255;

    public static FfxElement[] Elements(ElementFlags flags) => [.. Enum.GetValues<FfxElement>().Where(element => ((byte)flags & (byte)element) != 0)];

    public static List<StatusEffect> Statuses(in StatusMap chances, in StatusDurationMap? turns = null, StatusExtraFlags extra = StatusExtraFlags.NONE)
    {
        ReadOnlySpan<byte> chanceOf = MemoryMarshal.AsBytes(new ReadOnlySpan<StatusMap>(in chances));
        StatusDurationMap lasting = turns ?? default;
        ReadOnlySpan<byte> turnsOf = MemoryMarshal.AsBytes(new ReadOnlySpan<StatusDurationMap>(in lasting));

        List<StatusEffect> effects = [];
        for (int status = 0; status < chanceOf.Length; status++)
        {
            if (chanceOf[status] == 0) continue;
            int turn = status - (int)FirstWithTurns;
            effects.Add(new StatusEffect((FfxStatus)status, chanceOf[status], turn >= 0 ? turnsOf[turn] : 0));
        }
        foreach (FfxStatus status in Flagged<FfxStatus>((uint)extra, (int)FirstExtra)) effects.Add(new StatusEffect(status, ExtraChance, 0));
        return effects;
    }

    public static FfxStatus[] Statuses(StatusPermanentFlags permanent, StatusTemporalFlags temporal, StatusExtraFlags extra) =>
    [
        .. Flagged<FfxStatus>((uint)permanent),
        .. Flagged<FfxStatus>((uint)temporal, (int)FirstWithTurns),
        .. Flagged<FfxStatus>((uint)extra, (int)FirstExtra),
    ];

    // Bot: The members whose bits are set, bit 0 being the one numbered first.
    public static T[] Flagged<T>(uint flags, int first = 0) where T : unmanaged, Enum
    {
        List<T> set = [];
        for (int bit = 0; bit < 32; bit++)
        {
            var member = (T)Enum.ToObject(typeof(T), first + bit);
            if ((flags >> bit & 1) != 0 && Enum.IsDefined(member)) set.Add(member);
        }
        return [.. set];
    }
}
