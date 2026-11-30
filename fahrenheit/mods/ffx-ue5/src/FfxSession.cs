using System;

namespace FfxUe5;

// Bot: Names this FFX process's shared textures, so UE5 tells a restarted FFX's from the last one's, and a restarted FFX
// never shares under a name UE5 still holds open.
internal static class FfxSession
{
    public static readonly uint Id = (uint)Environment.ProcessId;
}
