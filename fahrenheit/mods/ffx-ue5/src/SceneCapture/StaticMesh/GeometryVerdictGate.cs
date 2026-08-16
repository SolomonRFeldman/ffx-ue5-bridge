using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

internal enum GateDecision { CaptureStatic, CaptureDynamic, Hold }

// Bot: Turns MeshGeometryIdentity's verdict into a per-draw decision. Recently CPU-written buffers
// are dynamic regardless, and Unknown holds the draw - invisible, deliberately - so a gap is seen,
// not silently leaked.
internal sealed class GeometryVerdictGate
{
    // Bot: PDynamicMesh geometry (swaying foliage) is CPU-rewritten every frame; authored buffers
    // upload once at load, and the window lets those settle static a couple of frames later.
    private const uint RecentWriteFrames = 2;

    private const uint UnknownWarnFrames = 10;
    private const long MaxHeldReports    = 8;

    private readonly FhLogger _logger;
    private readonly MeshGeometryIdentity _identity;

    private readonly Dictionary<nint, uint> _lastWriteFrame = new();
    private readonly Dictionary<nint, uint> _unknownSinceFrame = new();
    private readonly HashSet<nint> _heldWarned = new();

    private uint _frameIndex;
    private long _heldReports;

    public GeometryVerdictGate(FhLogger logger, MeshGeometryIdentity identity)
    {
        _logger   = logger;
        _identity = identity;
    }

    public void OnFrame() => _frameIndex++;

    public void NoteWrite(nint resource) => _lastWriteFrame[resource] = _frameIndex;

    public void Reset()
    {
        _lastWriteFrame.Clear();
        _unknownSinceFrame.Clear();
        _heldWarned.Clear();
    }

    public GateDecision Decide(nint vertexBuffer)
    {
        if (WrittenRecently(vertexBuffer)) return GateDecision.CaptureDynamic;

        switch (_identity.VerdictFor(vertexBuffer))
        {
            case GeometryVerdict.Static:
                ClearHold(vertexBuffer);
                return GateDecision.CaptureStatic;

            case GeometryVerdict.Dynamic:
                ClearHold(vertexBuffer);
                return GateDecision.CaptureDynamic;

            default:
                if (!_unknownSinceFrame.TryGetValue(vertexBuffer, out uint since))
                {
                    _unknownSinceFrame[vertexBuffer] = since = _frameIndex;
                }

                if (_frameIndex - since >= UnknownWarnFrames
                    && _heldWarned.Add(vertexBuffer)
                    && _heldReports++ < MaxHeldReports)
                {
                    _logger.Warning(
                        $"[scene-capture] buffer 0x{vertexBuffer:X8} unclaimed by any mesh and not " +
                        "CPU-written; its draws stay held.");
                }

                return GateDecision.Hold;
        }
    }

    private void ClearHold(nint buffer)
    {
        _unknownSinceFrame.Remove(buffer);
        _heldWarned.Remove(buffer);
    }

    private bool WrittenRecently(nint buffer)
        => _lastWriteFrame.TryGetValue(buffer, out uint frame) && _frameIndex - frame <= RecentWriteFrames;
}
