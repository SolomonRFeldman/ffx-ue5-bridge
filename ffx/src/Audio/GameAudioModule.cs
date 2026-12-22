using System;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends FFX's sound to UE5 instead of a device. As FFX starts FMOD, its output is switched to no device, stereo at
// 48 kHz in small blocks; once FMOD runs, FmodMixTap hands every mixed block to the game audio ring.
// FFX_UE5_NATIVE_AUDIO=1 leaves FFX's own output alone.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class GameAudioModule : FhModule
{
    private const int SampleRate  = 48000;
    private const int BlockFrames = 256;
    private const int BlockCount  = 4;

    // Bot: Any other channel count makes FMOD drop the speaker mode for raw output, where mono plays left only and pan does nothing.
    private const int KeepSpeakerMode = 0;

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int d_EventSystemInit(nint eventSystem, int maxChannels, uint flags, nint extraDriverData, uint eventFlags);

    // Bot: The C++ export FFX imports; FUN_00706820 (FfxFmod.cpp) is its one caller.
    private static FhCallHandle<d_EventSystemInit> EventSystemInit
        => new(new FhCallLocation("fmod_event.dll", "?init@EventSystem@FMOD@@QAG?AW4FMOD_RESULT@@HIPAXI@Z"));

    private readonly GameAudioRing _ring = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (Environment.GetEnvironmentVariable("FFX_UE5_NATIVE_AUDIO") == "1") return true;

        if (!EventSystemInit.hook(this, h_event_system_init))
            _logger.Error("[game-audio] Failed to hook FMOD's EventSystem::init; FFX plays its own sound.");
        return true;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private int h_event_system_init(nint eventSystem, int maxChannels, uint flags, nint extraDriverData, uint eventFlags)
    {
        nint system;
        FmodEx.FMOD_EventSystem_GetSystemObject(eventSystem, &system);
        bool routed = _ring.Open(SampleRate, _logger) && SetUpWithoutDevice(system);

        int result = EventSystemInit.chain_from(h_event_system_init).fnptr!(eventSystem, maxChannels, flags, extraDriverData, eventFlags);
        if (routed) InstallTap(system);
        return result;
    }

    private bool SetUpWithoutDevice(nint system)
    {
        int format, outChannels, maxInChannels, resampler, bits, rate;
        FmodEx.FMOD_System_GetSoftwareFormat(system, &rate, &format, &outChannels, &maxInChannels, &resampler, &bits);

        // Bot: The device goes last, so a format FMOD refuses leaves FFX playing its own sound.
        int[] results =
        [
            FmodEx.FMOD_System_SetSpeakerMode(system, FmodEx.SpeakerStereo),
            FmodEx.FMOD_System_SetSoftwareFormat(system, SampleRate, format, KeepSpeakerMode, maxInChannels, resampler),
            FmodEx.FMOD_System_SetDSPBufferSize(system, (uint)BlockFrames, BlockCount),
        ];
        bool formatSet = Array.TrueForAll(results, result => result == FmodEx.Ok);
        int output = formatSet ? FmodEx.FMOD_System_SetOutput(system, FmodEx.OutputNoSound) : FmodEx.Ok;
        if (formatSet && output == FmodEx.Ok) return true;

        _logger.Error($"[game-audio] FMOD refused the setup ({string.Join(", ", results)}, output {output}); FFX plays its own sound.");
        return false;
    }

    private void InstallTap(nint system)
    {
        int tapped = FmodMixTap.Install(system, _ring);
        if (tapped != FmodEx.Ok) _logger.Error($"[game-audio] FMOD refused the mix tap ({tapped}); FFX's sound is lost, as it has no device.");
    }
}
