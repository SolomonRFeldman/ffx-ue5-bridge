using System;

namespace FfxUe5;

// Bot: Names this FFX process's mirror textures, so UE5 tells a restarted FFX's textures from the last one's.
internal static class MirrorSession
{
    public static readonly uint Id = (uint)Environment.ProcessId;
}
