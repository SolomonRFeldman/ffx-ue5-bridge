using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Which set of assets is loaded, as a number that bumps when the game releases a cluster. Taken
// from the release call, not from draws - a mesh that stops drawing is just off-camera.
internal sealed unsafe class SceneGeneration
{
    // Bot: Phyre::PCluster::ClusterManager::releasePCluster. __thiscall; Fahrenheit's own hook chains.
    private const int ReleaseClusterRva = 0x29BEF0;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_ReleaseCluster(nint ptrThis, nint ptrCluster);

    private readonly FhLogger _logger;

    // Bot: Collapsed to one bump per frame so a load does not produce a generation per asset.
    private bool _released;

    public SceneGeneration(FhLogger logger) => _logger = logger;

    public int Current { get; private set; } = 1;

    public bool Install(FhModule owner)
    {
        if (Handle.hook(owner, h_release_cluster)) return true;

        _logger.Warning("releasePCluster hook failed; static meshes will outlive their scene.");
        return false;
    }

    public void OnFrame()
    {
        if (!_released) return;
        _released = false;

        Current++;
    }

    /// <summary>Bot: Forces a bump next frame.</summary>
    public void Bump() => _released = true;

    private static FhMethodHandle<d_ReleaseCluster> Handle
        => new(new FhMethodLocation("FFX.exe", ReleaseClusterRva));

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_release_cluster(nint ptrThis, nint ptrCluster)
    {
        if (ptrCluster != 0) _released = true;

        Handle.chain_from(h_release_cluster).fnptr!(ptrThis, ptrCluster);
    }
}
