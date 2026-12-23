using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: A DSP at the head of FMOD's graph, where the whole mix arrives: each block goes to the game audio ring and
// silence goes on toward FMOD's output.
internal static unsafe class FmodMixTap
{
    private static GameAudioRing? _ring;

    public static int Install(nint system, GameAudioRing ring)
    {
        _ring = ring;

        FmodEx.DspDescription description = default;
        ReadOnlySpan<byte> name = "ffx-ue5-bridge game audio"u8;
        for (int i = 0; i < name.Length; i++) description.Name[i] = name[i];
        description.Read = (nint)(delegate* unmanaged[Stdcall]<nint, float*, float*, uint, int, int, int>)&Read;

        nint dsp, connection;
        int created = FmodEx.FMOD_System_CreateDSP(system, &description, &dsp);
        return created != FmodEx.Ok ? created : FmodEx.FMOD_System_AddDSP(system, dsp, &connection);
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvStdcall)])]
    private static int Read(nint state, float* input, float* output, uint length, int inChannels, int outChannels)
    {
        if (inChannels == GameAudioRing.Channels) _ring!.Write(input, (int)length);
        new Span<float>(output, (int)length * outChannels).Clear();
        return FmodEx.Ok;
    }
}
