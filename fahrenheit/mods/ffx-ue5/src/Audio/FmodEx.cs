using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: The parts of FMOD Ex 4.44's C API (fmodex.dll, fmod_event.dll beside FFX.exe) the game audio route uses.
internal static unsafe class FmodEx
{
    public const int Ok             = 0;
    public const int OutputNoSound  = 2; // Bot: FMOD_OUTPUTTYPE_NOSOUND: mixes in real time on its own timer, no device.
    public const int SpeakerStereo  = 2; // Bot: FMOD_SPEAKERMODE_STEREO

    // Bot: FMOD_DSP_DESCRIPTION, 96 bytes on x86. Only Name and Read are used; FMOD copies it in createDSP.
    [StructLayout(LayoutKind.Sequential)]
    public struct DspDescription
    {
        public fixed byte Name[32];
        public uint Version;
        public int  Channels;
        public nint Create, Release, Reset, Read, SetPosition;
        public int  NumParameters;
        public nint ParamDesc, SetParameter, GetParameter, Config;
        public int  ConfigWidth, ConfigHeight;
        public nint UserData;
    }

    [DllImport("fmod_event.dll")] public static extern int FMOD_EventSystem_GetSystemObject(nint eventSystem, nint* system);

    [DllImport("fmodex.dll")] public static extern int FMOD_System_SetOutput(nint system, int output);
    [DllImport("fmodex.dll")] public static extern int FMOD_System_SetSpeakerMode(nint system, int mode);
    [DllImport("fmodex.dll")] public static extern int FMOD_System_SetDSPBufferSize(nint system, uint length, int buffers);
    [DllImport("fmodex.dll")] public static extern int FMOD_System_GetSoftwareFormat(nint system, int* rate, int* format, int* outChannels, int* maxInChannels, int* resampler, int* bits);
    [DllImport("fmodex.dll")] public static extern int FMOD_System_SetSoftwareFormat(nint system, int rate, int format, int outChannels, int maxInChannels, int resampler);
    [DllImport("fmodex.dll")] public static extern int FMOD_System_CreateDSP(nint system, DspDescription* description, nint* dsp);
    [DllImport("fmodex.dll")] public static extern int FMOD_System_AddDSP(nint system, nint dsp, nint* connection);
}
