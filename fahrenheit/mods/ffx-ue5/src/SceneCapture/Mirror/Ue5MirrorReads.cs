using System;

namespace FfxUe5;

// Bot: Render thread. The FFX frames UE5 may still read mirror pixels of: the ones its GPU is still drawing with, the
// one it shows and the one it picked to show next, as the plugin's FFXMirrorReadTracker publishes them through the frame
// gate. While UE5 isn't running it reads none; while its list can't be read whole, every frame counts as read.
internal sealed class Ue5MirrorReads
{
    private const int ReadAttempts = 8;

    private readonly uint[] _frames = new uint[FrameGateChannel.HeldMirrorFrameCapacity];
    private int  _count;
    private bool _readsAll;

    public void Refresh()
    {
        _readsAll = false;
        _count    = 0;
        if (!FrameGateChannel.UeAlive) return;

        for (int attempt = 0; attempt < ReadAttempts; attempt++)
        {
            if (FrameGateChannel.TryReadHeldMirrorFrames(_frames, out _count)) return;
        }
        _readsAll = true;
    }

    public bool StillReads(uint frameId) => _readsAll || Array.IndexOf(_frames, frameId, 0, _count) >= 0;

    public string Describe() =>
        !FrameGateChannel.UeAlive ? "UE5 isn't running"
        : _readsAll               ? "UE5's list was mid-write"
        :                           $"UE5 holds frames {string.Join(", ", _frames[.._count])}";
}
