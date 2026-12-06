using System.Numerics;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: A battle character by its chr id (NoChr for a field actor) and, when it has a model, its actor's slot in FFX's
// actor array, where FFX draws it and its model points (all render space).
internal readonly record struct BattleParticipant(byte Chr, bool HasActor, ushort ActorSlot, Matrix4x4 RenderMatrix, Vector3[]? Points)
{
    public const byte NoChr = 0xFF;
}

// Bot: Reads a battle character (chr id 0-0x1E), or any actor, for UE5's placement.
internal static unsafe class BattleParticipantReader
{
    public const int ChrCount = 0x1F;

    public static BattleParticipant Read(byte chr)
    {
        Chr* characters = Globals.Battle.player_characters;
        byte* actor = characters == null || chr >= ChrCount ? null : (byte*)characters[chr].actor;
        return actor == null ? new BattleParticipant(chr, false, 0, Matrix4x4.Identity, null) : ReadActor(actor, chr);
    }

    public static BattleParticipant ReadActor(byte* actor, byte chr = BattleParticipant.NoChr) =>
        new(chr, true, (ushort)ActorArray.SlotOf((nint)actor), ActorPlacementReader.ReadRenderMatrix(actor), ModelPointReader.Read(actor));
}

// Bot: A participant as the plugin's FFXBattleParticipant reads it, Stride bytes: chr u8, has-actor u8, actor slot u16,
// pad, the render matrix at +16 (16 x f32, row-vector), the model points at +80 (PointCount x f32 xyz), all FFX
// render space.
internal static class BattleParticipantLayout
{
    public const int Stride = 352;

    private const int Matrix = 16;
    private const int Points = 80;

    public static void Write(SharedMemoryChannel channel, int at, BattleParticipant participant)
    {
        Matrix4x4 matrix = participant.RenderMatrix;
        channel.WriteByte  (at + 0, participant.Chr);
        channel.WriteByte  (at + 1, participant.HasActor ? (byte)1 : (byte)0);
        channel.WriteUInt16(at + 2, participant.ActorSlot);
        channel.WriteStruct(at + Matrix, ref matrix);

        if (participant.Points == null) return;
        for (int point = 0; point < ModelPointReader.PointCount; point++)
        {
            Vector3 position = participant.Points[point];
            channel.WriteStruct(at + Points + point * 12, ref position);
        }
    }
}
