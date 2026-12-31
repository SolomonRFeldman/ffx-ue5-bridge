using System.Numerics;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: A battle character by its chr id and, when it has a model, its actor's slot in FFX's
// actor array, where FFX draws it and its model points (all render space).
internal readonly record struct BattleParticipant(byte Chr, bool HasActor, ushort ActorSlot, Matrix4x4 RenderMatrix, Vector3[]? Points)
{
    // Bot: What FFX writes where a chr id would be, for nobody.
    public const byte FfxNobody = 0xFF;
}

// Bot: Reads a battle character (chr id 0-0x1E) for UE5's placement.
internal static unsafe class BattleParticipantReader
{
    public const int ChrCount = 0x1F;

    public static BattleParticipant Read(byte chr)
    {
        Chr* characters = Globals.Battle.player_characters;
        byte* actor = characters == null || chr >= ChrCount ? null : (byte*)characters[chr].actor;
        if (actor == null) return new BattleParticipant(chr, false, 0, Matrix4x4.Identity, null);

        return new(chr, true, (ushort)ActorArray.SlotOf((nint)actor), ActorPlacementReader.ReadRenderMatrix(actor), ModelPointReader.Read(actor));
    }
}
