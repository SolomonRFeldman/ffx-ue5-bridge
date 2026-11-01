using System.Numerics;

using Fahrenheit;

namespace FfxUe5;

internal readonly record struct FieldParticleEntry(int Index, ushort ScriptId, Vector3 Position, Vector3 Rotation, Vector3 Scale);

// Bot: The loaded room's field particle (fp) table, as FFX holds it. Header at *0xD2C258: +4 u16 entry
// count, entries from +0x20 with stride 0x50 (position +0x00, euler rotation +0x10, scale +0x20,
// script ID +0x44). pppFpLoop runs nothing while g_fpActive (0xCEC1F0) is 0.
internal static unsafe class FieldParticleTable
{
    private const nint ActiveRva      = 0x8EC1F0;
    private const nint HeaderPtrRva   = 0x92C258;
    private const int  EntriesOffset  = 0x20;
    private const int  EntryStride    = 0x50;

    public static int EntryCount
    {
        get
        {
            byte* header = Header;
            return header == null ? 0 : *(ushort*)(header + 4);
        }
    }

    public static FieldParticleEntry ReadEntry(int index)
    {
        byte* entry = Header + EntriesOffset + index * EntryStride;
        return new FieldParticleEntry(
            index,
            *(ushort*)(entry + 0x44),
            *(Vector3*)entry,
            WithoutNaN(*(Vector3*)(entry + 0x10)),
            *(Vector3*)(entry + 0x20));
    }

    private static byte* Header
        => FhUtil.get_at<int>(ActiveRva) == 0 ? null : (byte*)FhUtil.get_at<nint>(HeaderPtrRva);

    // Bot: Some authored rotations hold NaN (bsil05 entry 1).
    private static Vector3 WithoutNaN(Vector3 value)
        => new(float.IsNaN(value.X) ? 0 : value.X, float.IsNaN(value.Y) ? 0 : value.Y, float.IsNaN(value.Z) ? 0 : value.Z);
}
