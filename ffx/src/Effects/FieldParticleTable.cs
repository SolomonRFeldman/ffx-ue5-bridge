using Fahrenheit;

namespace FfxUe5;

// Bot: The loaded room's field particle (fp) table, as FFX holds it: the map file's fp section, header at
// *0xD2C258 with the u16 entry count at +4. pppFpLoop runs nothing while g_fpActive (0xCEC1F0) is 0.
internal static unsafe class FieldParticleTable
{
    private const nint ActiveRva      = 0x8EC1F0;
    private const nint HeaderPtrRva   = 0x92C258;

    public static int EntryCount
    {
        get
        {
            byte* header = Header;
            return header == null ? 0 : *(ushort*)(header + 4);
        }
    }

    private static byte* Header
        => FhUtil.get_at<int>(ActiveRva) == 0 ? null : (byte*)FhUtil.get_at<nint>(HeaderPtrRva);
}
