using System;
using System.Runtime.InteropServices;

using Fahrenheit;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Follows FFX's voice player, which plays one recording at a time, on the field and in battle. FFX's sound thread
// drives it, so a recording is read only once it plays.
internal sealed unsafe class VoiceSource
{
    // Bot: DAT_00ce9010, FFX's sound manager, its FfxFmod at +8 and that one's FmodVoice at +0x10.
    private const nint OffsetSoundManager = 0x8E9010;
    private const int  OffsetFmod         = 0x08;
    private const int  OffsetVoice        = 0x10;

    // Bot: FmodVoice fields: the FMOD event, set while a recording is loaded, and 1 from FUN_0070b5c0's start of it.
    private const int OffsetEvent   = 0x14;
    private const int OffsetNames   = 0x24;
    private const int OffsetStarted = 0x40;

    // Bot: VoiceIDMapper.txt as FUN_0070ab90 loads it: "ML", a count, then an id and its name's offset for each.
    private const int NameCountAt = 4;
    private const int NameRowsAt  = 8;

    private static readonly CachedCall<FfxCall.d_FUN_0030add0> Load = new(() => FfxCall.FUN_0030add0);

    // Bot: The recording loaded last, noted as it loads because FFX forgets its id on starting it.
    private volatile uint _loadedId;

    private VoiceRecord _voice = new(0, false, 0, "");
    private nint _event;

    public void Install(FhModule owner, FhLogger logger)
    {
        if (!Load.Hook(owner, h_load)) logger.Error("[dialogue] voice hook failed: voices won't be named");
    }

    private uint h_load(nint voice, uint id, uint argument)
    {
        // Bot: Noted after the call, which ends the recording before it: until then that one still counts as playing.
        uint result = Load.Next(voice, id, argument);
        _loadedId = id;
        return result;
    }

    public VoiceRecord Read()
    {
        byte* voice   = Voice();
        nint  current = voice == null || *(int*)(voice + OffsetStarted) != 1 ? 0 : *(nint*)(voice + OffsetEvent);
        if (current == 0)
        {
            _event = 0;
            return _voice = _voice with { Playing = false };
        }

        uint id = _loadedId;
        if (current == _event && (int)id == _voice.Id) return _voice;

        _event = current;
        return _voice = new VoiceRecord(_voice.Number + 1, true, (int)id, NameOf(voice, id));
    }

    private static byte* Voice()
    {
        byte* manager = *FhUtil.ptr_at<nint>(OffsetSoundManager) is var address and not 0 ? (byte*)address : null;
        byte* fmod    = manager == null ? null : *(byte**)(manager + OffsetFmod);
        return fmod == null ? null : *(byte**)(fmod + OffsetVoice);
    }

    private static string NameOf(byte* voice, uint id)
    {
        byte* names = *(byte**)(voice + OffsetNames);
        if (names == null) return "";

        var rows = new ReadOnlySpan<(uint Id, uint Name)>(names + NameRowsAt, *(int*)(names + NameCountAt));
        foreach ((uint rowId, uint name) in rows)
            if (rowId == id) return Marshal.PtrToStringUTF8((nint)(names + name)) ?? "";
        return "";
    }
}
