namespace FfxUe5;

// Bot: Which set of assets is loaded, as a number that bumps once per frame in which the game released a cluster. Taken
// from releasePCluster (ClusterTrackingModule's hook), not from draws - a mesh that stops drawing is just off-camera.
internal sealed class SceneGeneration
{
    private readonly ClusterSourceMap _clusters;

    private int  _seenReleases;
    private bool _bumpRequested;

    public SceneGeneration(ClusterSourceMap clusters)
    {
        _clusters     = clusters;
        _seenReleases = clusters.ReleaseCount;
    }

    public int Current { get; private set; } = 1;

    public void OnFrame()
    {
        int releases = _clusters.ReleaseCount;
        if (releases == _seenReleases && !_bumpRequested) return;

        _seenReleases  = releases;
        _bumpRequested = false;
        Current++;
    }

    /// <summary>Bot: Forces a bump next frame.</summary>
    public void Bump() => _bumpRequested = true;
}
