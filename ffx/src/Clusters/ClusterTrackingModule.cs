using System;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Fills ClusterSourceMap. loadPCluster is the only place the path exists, but the cluster's pointers are
// unresolved until FixupClusters, which gets no path - so load records the path and fixup walks the cluster.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class ClusterTrackingModule : FhModule
{
    private const int LoadClusterRva    = 0x29B940; // ClusterManager::loadPCluster
    private const int FixupClustersRva  = 0x223580; // PApplication::FixupClusters
    private const int ReleaseClusterRva = 0x29BDB0; // ClusterManager::releasePCluster

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate nint d_LoadCluster(nint ptrThis, byte* fileName);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_FixupClusters(nint* clusters, int clusterCount);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_ReleaseCluster(nint ptrThis, nint cluster);

    private static FhCallHandle<d_LoadCluster>    LoadCluster    => new(new FhCallLocation("FFX.exe", LoadClusterRva));
    private static FhCallHandle<d_FixupClusters>  FixupClusters  => new(new FhCallLocation("FFX.exe", FixupClustersRva));
    private static FhCallHandle<d_ReleaseCluster> ReleaseCluster => new(new FhCallLocation("FFX.exe", ReleaseClusterRva));

    private readonly ClusterSourceMap _sources = ClusterSourceMap.Shared;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        bool hooked = LoadCluster.hook(this, h_load_cluster)
                   && FixupClusters.hook(this, h_fixup_clusters)
                   && ReleaseCluster.hook(this, h_release_cluster);
        if (!hooked) _logger.Error("[clusters] cluster tracking hooks failed");
        return hooked;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvThiscall)])]
    private nint h_load_cluster(nint ptrThis, byte* fileName)
    {
        nint cluster = LoadCluster.chain_from(h_load_cluster).fnptr!(ptrThis, fileName);

        string? path = cluster == 0 || fileName == null ? null : Marshal.PtrToStringAnsi((nint)fileName);
        if (!string.IsNullOrEmpty(path)) _sources.RecordLoad(cluster, path);

        return cluster;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    private int h_fixup_clusters(nint* clusters, int clusterCount)
    {
        int result = FixupClusters.chain_from(h_fixup_clusters).fnptr!(clusters, clusterCount);
        if (result != 0 || clusters == null) return result;

        for (int i = 0; i < clusterCount; i++)
        {
            nint cluster = clusters[i];
            if (cluster == 0 || !_sources.TryGetPath(cluster, out string? path)) continue;

            try
            {
                _sources.RecordObjects(cluster, path, ClusterMeshObjects.Of(cluster));
            }
            catch (Exception ex)
            {
                _logger.Warning($"[clusters] failed to walk {path}: {ex.Message}");
            }
        }

        return result;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvThiscall)])]
    private void h_release_cluster(nint ptrThis, nint cluster)
    {
        if (cluster != 0) _sources.RecordRelease(cluster);
        ReleaseCluster.chain_from(h_release_cluster).fnptr!(ptrThis, cluster);
    }
}
