using System;

namespace FfxUe5;

// Bot: Tells whether a piece of FFX's memory changed since it was last asked about.
internal sealed class MemoryWatch
{
    private byte[]? _seen;

    public bool HasChanged(ReadOnlySpan<byte> memory)
    {
        if (_seen is not null && memory.SequenceEqual(_seen)) return false;

        _seen = memory.ToArray();
        return true;
    }
}
