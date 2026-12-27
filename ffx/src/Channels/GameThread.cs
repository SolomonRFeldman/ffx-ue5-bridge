using System;

namespace FfxUe5;

// Bot: The thread FFX's steps run on. FFX draws on another, where a mod's draw hooks run too.
internal static class GameThread
{
    // Bot: 0 before FFX's first step, while modules load.
    private static int _id;

    public static bool IsCurrent => _id == 0 || _id == Environment.CurrentManagedThreadId;

    public static void Mark() => _id = Environment.CurrentManagedThreadId;
}
