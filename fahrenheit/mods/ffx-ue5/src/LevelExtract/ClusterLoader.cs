using System.Runtime.InteropServices;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Loads a Phyre cluster on demand and releases it after use, through the same engine entries
// Fahrenheit's cluster map hooks - so a load made here registers there and is queryable by path.
internal sealed unsafe class ClusterLoader
{
    // Bot: ClusterManager::loadPCluster / releasePCluster (__thiscall) and PApplication::FixupClusters
    // (cdecl), plus the ClusterManager global. RVAs shared with fahrenheit-src call.cs / peloader.cs.
    private const int  LoadClusterRva    = 0x29BA80;
    private const int  ReleaseClusterRva = 0x29BEF0;
    private const int  FixupClustersRva  = 0x223740;
    private const nint AddrClusterMgr    = 0x8CCA44;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate nint d_LoadPCluster(nint self, byte* pathUtf8);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_ReleasePCluster(nint self, nint cluster);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_FixupClusters(nint* clusters, int count);

    private static FhMethodHandle<d_LoadPCluster> LoadPCluster
        => new(new FhMethodLocation("FFX.exe", LoadClusterRva));

    private static FhMethodHandle<d_ReleasePCluster> ReleasePCluster
        => new(new FhMethodLocation("FFX.exe", ReleaseClusterRva));

    private static FhMethodHandle<d_FixupClusters> FixupClusters
        => new(new FhMethodLocation("FFX.exe", FixupClustersRva));

    private readonly FhLogger _logger;

    public ClusterLoader(FhLogger logger) => _logger = logger;

    public nint Load(string clusterPath)
    {
        nint manager = *FhUtil.ptr_at<nint>(AddrClusterMgr);
        nint cluster = manager != 0 ? Open(manager, clusterPath) : 0;
        if (cluster != 0 && FixupClusters.fnptr!(&cluster, 1) == 0) return cluster;

        _logger.Warning($"[cluster-loader] FFX couldn't load {clusterPath} (manager {manager:X}, cluster {cluster:X})");
        return 0;
    }

    private static nint Open(nint manager, string clusterPath)
    {
        fixed (byte* path = Encoding.UTF8.GetBytes(clusterPath + '\0')) return LoadPCluster.fnptr!(manager, path);
    }

    public void Release(nint cluster)
    {
        if (cluster == 0) return;

        nint manager = *FhUtil.ptr_at<nint>(AddrClusterMgr);
        if (manager == 0) return;

        ReleasePCluster.fnptr!(manager, cluster);
    }
}
