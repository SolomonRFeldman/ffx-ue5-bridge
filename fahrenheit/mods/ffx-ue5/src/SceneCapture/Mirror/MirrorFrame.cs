using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: A mirror layer that draws straight into the ring slot UE5 reads.
internal unsafe interface IMirrorFrameLayer
{
    // Bot: Clears the slot if nothing drew into it this frame, so it never shows the frame a ring's turn ago.
    void Finish(ID3D11DeviceContext* deviceContext, int slot, uint frameId);

    void Abandon();
}

internal enum MirrorFrameEnd { Published, NoStep, DrawnForAnotherFrame }

// Bot: Render thread. The ring slot the frame being drawn goes into, shared by the scene and UI mirrors so UE5 reads
// every layer of the frame it paired its camera with. Opened at the frame's first mirror draw, closed at its Present,
// where its fence tells UE5 the slot is complete.
internal static unsafe class MirrorFrame
{
    public const int SlotCount = 8;

    private static readonly List<IMirrorFrameLayer> _layers = [];

    private static MirrorFrameFence? _fence;
    private static bool _open;
    private static bool _stepped;
    private static uint _frameId;

    public static void AddLayer(IMirrorFrameLayer layer) => _layers.Add(layer);

    // Bot: Every layer requires it, so it exists from FFX's first mirror draw, whichever layer that is.
    public static bool EnsureFenceCreated(FhLogger logger, ID3D11Device* device)
    {
        _fence ??= new MirrorFrameFence(logger);
        return _fence.EnsureCreated(device);
    }

    // Bot: False when no step is behind the frame (FFX's few Presents at boot and loads): it's never published.
    public static bool TryGetSlot(out int slot)
    {
        if (!_open)
        {
            _open    = true;
            _stepped = FrameSequence.TryPeekUnpresented(out _frameId);
        }

        slot = SlotOf(_frameId);
        return _stepped;
    }

    public static MirrorFrameEnd Close(ID3D11DeviceContext* deviceContext, uint frameId, bool stepped)
    {
        bool drawnForAnotherFrame = _open && _stepped && _frameId != frameId;
        _open = false;

        MirrorFrameEnd end = !stepped            ? MirrorFrameEnd.NoStep
                           : drawnForAnotherFrame ? MirrorFrameEnd.DrawnForAnotherFrame
                           :                        MirrorFrameEnd.Published;

        foreach (IMirrorFrameLayer layer in _layers)
        {
            if (end == MirrorFrameEnd.Published) layer.Finish(deviceContext, SlotOf(frameId), frameId);
            else layer.Abandon();
        }

        if (end == MirrorFrameEnd.Published) _fence?.Signal(deviceContext, frameId);
        return end;
    }

    // Bot: A Present before the capture has a device context; nothing is published.
    public static void Abandon()
    {
        _open = false;
        foreach (IMirrorFrameLayer layer in _layers) layer.Abandon();
    }

    private static int SlotOf(uint frameId) => (int)(frameId % SlotCount);
}
