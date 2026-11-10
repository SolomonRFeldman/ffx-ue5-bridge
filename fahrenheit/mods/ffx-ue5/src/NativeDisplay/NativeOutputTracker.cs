using System.Collections.Generic;

namespace FfxUe5;

// Bot: Learns which of FFX's render targets feed something the mod uses. A target is read when a mirror replay samples
// it, when UE5 receives a copy of it, or when a draw into a read target samples or depth-tests against it, this frame
// or the last. Draws are skipped only into targets FFX has cleared every frame for a while, this one included, and
// nothing has read meanwhile: a target it doesn't clear, like a glyph atlas, keeps its pixels for later reads.
internal sealed class NativeOutputTracker
{
    private const int UnreadFramesBeforeSkipping = 30;
    private const int ViewCacheFrames            = 60;

    private sealed class Target
    {
        public int ClearedSinceFrame;
        public int LastClearedFrame = int.MinValue / 2;
        public int LastReadFrame    = int.MinValue / 2;
    }

    private readonly record struct DrawEdge(nint ColourTarget, nint DepthTarget, int SampledStart, int SampledCount);

    private readonly Dictionary<nint, nint> _resourceByView = new();
    private readonly Dictionary<nint, Target> _targets = new();
    private readonly HashSet<nint> _readThisFrame = new();

    private List<DrawEdge> _edges = new();
    private List<DrawEdge> _previousEdges = new();
    private List<nint> _sampled = new();
    private List<nint> _previousSampled = new();

    private int _frame;

    // Bot: For every draw FFX issues itself; false for draws with no colour or depth target.
    public bool IsUnread(nint renderTargetView, nint depthStencilView, nint[] shaderResourceViews)
    {
        nint colourTarget = ResourceOf(renderTargetView);
        nint depthTarget  = ResourceOf(depthStencilView);

        int sampledStart = _sampled.Count;
        foreach (nint view in shaderResourceViews)
        {
            nint sampled = ResourceOf(view);
            if (sampled != 0) _sampled.Add(sampled);
        }
        _edges.Add(new DrawEdge(colourTarget, depthTarget, sampledStart, _sampled.Count - sampledStart));

        if (colourTarget == 0 && depthTarget == 0) return false;

        bool colourUnread = IsTargetUnread(colourTarget);
        bool depthUnread  = IsTargetUnread(depthTarget);
        return colourUnread && depthUnread;
    }

    public void NoteReplayRead(nint[] shaderResourceViews)
    {
        foreach (nint view in shaderResourceViews)
        {
            nint sampled = ResourceOf(view);
            if (sampled != 0) _readThisFrame.Add(sampled);
        }
    }

    public void NoteCleared(nint view)
    {
        nint resource = ResourceOf(view);
        if (resource == 0) return;

        Target target = TargetOf(resource);
        if (target.LastClearedFrame < _frame - 1) target.ClearedSinceFrame = _frame;
        target.LastClearedFrame = _frame;
    }

    public void NoteSharedRead(nint resource)
    {
        if (resource != 0) _readThisFrame.Add(resource);
    }

    public void EndFrame()
    {
        PropagateReads(_edges, _sampled);
        PropagateReads(_previousEdges, _previousSampled);
        PropagateReads(_edges, _sampled);

        foreach (nint read in _readThisFrame)
        {
            if (_targets.TryGetValue(read, out Target? target)) target.LastReadFrame = _frame;
        }
        _readThisFrame.Clear();

        (_previousEdges, _edges) = (_edges, _previousEdges);
        (_previousSampled, _sampled) = (_sampled, _previousSampled);
        _edges.Clear();
        _sampled.Clear();

        _frame++;
        if (_frame % ViewCacheFrames == 0) _resourceByView.Clear();
    }

    private void PropagateReads(List<DrawEdge> edges, List<nint> sampled)
    {
        bool grew = true;
        while (grew)
        {
            grew = false;
            for (int i = edges.Count - 1; i >= 0; i--)
            {
                DrawEdge edge = edges[i];
                if (!_readThisFrame.Contains(edge.ColourTarget) && !_readThisFrame.Contains(edge.DepthTarget)) continue;

                if (edge.DepthTarget != 0) grew |= _readThisFrame.Add(edge.DepthTarget);
                for (int s = edge.SampledStart; s < edge.SampledStart + edge.SampledCount; s++)
                    grew |= _readThisFrame.Add(sampled[s]);
            }
        }
    }

    private bool IsTargetUnread(nint resource)
    {
        if (resource == 0) return true;

        Target target = TargetOf(resource);
        return target.LastClearedFrame == _frame
            && _frame - target.ClearedSinceFrame >= UnreadFramesBeforeSkipping
            && _frame - target.LastReadFrame >= UnreadFramesBeforeSkipping;
    }

    private Target TargetOf(nint resource)
    {
        if (!_targets.TryGetValue(resource, out Target? target))
        {
            target = new Target();
            _targets[resource] = target;
        }
        return target;
    }

    private nint ResourceOf(nint view)
    {
        if (view == 0) return 0;
        if (_resourceByView.TryGetValue(view, out nint cached)) return cached;

        nint resource = 0;
        unsafe
        {
            FfxD3D11Calls.D3D11_ID3D11View_GetResource(view).fnptr!(view, &resource);
            if (resource != 0) FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
        }
        _resourceByView[view] = resource;
        return resource;
    }
}
