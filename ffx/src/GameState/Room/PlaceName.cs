using System;
using System.Text;

using Fahrenheit;
using Fahrenheit.FFX;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: The place FFX's save menu shows for the room.
internal sealed unsafe class PlaceName(FhLogger logger)
{
    private const int Capacity = 256;

    // Bot: The title's, which FFX names "None".
    private const ushort NoPlace = 0;

    private (ushort Index, FhLangId Language)? _read;
    private string _name = "";

    public string Read()
    {
        SaveData* save = Globals.save_data;
        ushort index = save->atel_force_place_id != 0 ? save->atel_force_place_id_value : save->atel_save_dic_index;
        if (_read == (index, FhLanguage.lang_text)) return _name;

        _read = (index, FhLanguage.lang_text);
        return _name = Decode(index);
    }

    private string Decode(ushort index)
    {
        if (index == NoPlace) return "";

        byte* text = Fahrenheit.FhCall.AtelGetSaveDicName.fnptr!(index, 0);
        if (text == null)
        {
            logger.Warning($"[room] FFX has no place name {index}");
            return "";
        }

        Span<byte> decoded = stackalloc byte[Capacity];
        int length = FhEncoding.decode(new ReadOnlySpan<byte>(text, Capacity), decoded, flags: FhEncodingFlags.IMPLICIT_END);
        return Encoding.UTF8.GetString(decoded[..length]);
    }
}
