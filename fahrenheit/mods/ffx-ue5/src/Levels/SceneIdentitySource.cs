using System;
using System.Runtime.InteropServices;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Gathers the FFX scene identity data, and whether a field script holds the player.
internal sealed unsafe class SceneIdentitySource
{
    private const nint ADDR_SAVE_DATA             = 0xD2CA90;
    private const nint SAVEDATA_SAVE_DIC_INDEX    = 0xE;
    private const nint SAVEDATA_FORCE_PLACE_VALUE = 0xD4;
    private const nint SAVEDATA_FORCE_PLACE_FLAG  = 0xD6;

    private const nint ADDR_LEVEL_OBJECT = 0x8CB9D8;
    private const nint LEVEL_NAME        = 0xFAF0;

    private const nint ADDR_ATEL_GET_SAVE_DIC_NAME = 0x46C430;

    private const int DisplayNameCapacity = 256;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate byte* d_atel_get_save_dic_name(ushort dic_index, uint mode);

    private static FhCallHandle<d_atel_get_save_dic_name> AtelGetSaveDicName
        => new(new FhCallLocation("FFX.exe", ADDR_ATEL_GET_SAVE_DIC_NAME));

    private readonly FhLogger _logger;

    private string _level_name   = "";
    private string _display_name = "";

    public SceneIdentitySource(FhLogger logger) => _logger = logger;

    public SceneIdentity Read()
    {
        string level_name = ReadLevelName();
        if (level_name != _level_name)
        {
            _level_name   = level_name;
            _display_name = ReadDisplayName(SaveDictionaryIndex(FhUtil.ptr_at<byte>(ADDR_SAVE_DATA)));
            _logger.Info($"[FFX-UE5] SCENE: {_level_name} '{_display_name}'");
        }

        return new SceneIdentity(_level_name, _display_name, ScriptTakeover.IsActive());
    }

    private static ushort SaveDictionaryIndex(byte* save_data)
    {
        return *(save_data + SAVEDATA_FORCE_PLACE_FLAG) != 0
            ? *(ushort*)(save_data + SAVEDATA_FORCE_PLACE_VALUE)
            : *(ushort*)(save_data + SAVEDATA_SAVE_DIC_INDEX);
    }

    public static string ReadLevelName()
    {
        nint ptr_level = *FhUtil.ptr_at<nint>(ADDR_LEVEL_OBJECT);
        if (ptr_level == 0)
            return "";

        nint ptr_name = *(nint*)(ptr_level + LEVEL_NAME) & ~(nint)1;
        return ptr_name == 0 ? "" : (Marshal.PtrToStringAnsi(ptr_name) ?? "").Trim('/');
    }

    private string ReadDisplayName(ushort save_dictionary_index)
    {
        byte* ptr_encoded = AtelGetSaveDicName.fnptr!(save_dictionary_index, 0);
        if (ptr_encoded == null)
        {
            _logger.Warning($"SceneIdentitySource::ReadDisplayName - no entry for save dictionary index {save_dictionary_index}");
            return "";
        }

        ReadOnlySpan<byte> encoded = new(ptr_encoded, DisplayNameCapacity);
        Span<byte>         decoded = stackalloc byte[DisplayNameCapacity];

        int length = FhEncoding.decode(encoded, decoded, flags: FhEncodingFlags.IMPLICIT_END);
        return Encoding.UTF8.GetString(decoded[..length]);
    }
}
