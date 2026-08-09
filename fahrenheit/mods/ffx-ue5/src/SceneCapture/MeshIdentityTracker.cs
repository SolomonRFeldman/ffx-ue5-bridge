using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Maps a captured draw back to the asset it came from. renderMeshInstance runs immediately before
// the draws for one mesh, so the instance it receives identifies whatever is captured inside it.
internal sealed unsafe class MeshIdentityTracker
{
    // Phyre::PRendering::PRendererBase::renderMeshInstance. __thiscall, verified by RET 0x10.
    private const int RenderMeshInstanceRva = 0x1B9C30;

    private const int MeshOffset = 0x00;   // PMeshInstance::m_mesh
    private const int NameOffset = 0x2C;   // PMeshInstance::m_name

    private const int MaxCachedMeshes = 4096;   // cluster release recycles pointers

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_RenderMeshInstance(
        nint ptrThis, nint ptrInstance, nint ptrMaterialSet, int instanceSegment, int passId);

    private readonly FhLogger _logger;
    private readonly Dictionary<nint, string> _clusterByMesh = new();

    private nint _currentInstance;

    public MeshIdentityTracker(FhLogger logger) => _logger = logger;

    public bool Install(FhModule owner)
    {
        if (Handle.hook(owner, h_render_mesh_instance)) return true;

        _logger.Warning("renderMeshInstance hook failed; captured draws stay anonymous.");
        return false;
    }

    /// <summary>
    ///     The asset the draw being captured came from. The cluster path is the unambiguous
    ///     identity; the shape name is only what the mesh was exported as.
    /// </summary>
    public bool TryDescribeCurrent(out string clusterPath, out string shapeName)
    {
        clusterPath = string.Empty;
        shapeName   = string.Empty;

        nint instance = _currentInstance;
        if (instance == 0) return false;

        shapeName = ReadName(instance);

        // Resolve on the PMesh: skinned actors render through clones that are not cluster members,
        // but every clone points back at its cluster's one PMesh.
        nint mesh = *(nint*)(instance + MeshOffset);
        if (mesh == 0) return false;

        if (!_clusterByMesh.TryGetValue(mesh, out string? path))
        {
            path = FhApi.Clusters.try_get_source(mesh, out string? resolved) ? resolved : "<unresolved>";

            if (_clusterByMesh.Count >= MaxCachedMeshes) _clusterByMesh.Clear();
            _clusterByMesh[mesh] = path;
        }

        clusterPath = path;
        return true;
    }

    private static FhMethodHandle<d_RenderMeshInstance> Handle
        => new(new FhMethodLocation("FFX.exe", RenderMeshInstanceRva));

    // Names read back missing their leading byte ('olySurfaceShape30'); do not match on a literal.
    private static string ReadName(nint instance)
    {
        nint buffer = *(nint*)(instance + NameOffset);
        return buffer == 0 ? string.Empty : Marshal.PtrToStringAnsi(buffer) ?? string.Empty;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_render_mesh_instance(
        nint ptrThis, nint ptrInstance, nint ptrMaterialSet, int instanceSegment, int passId)
    {
        nint previous = _currentInstance;
        _currentInstance = ptrInstance;

        try
        {
            Handle.chain_from(h_render_mesh_instance)
                  .fnptr!(ptrThis, ptrInstance, ptrMaterialSet, instanceSegment, passId);
        }
        finally
        {
            _currentInstance = previous;
        }
    }
}
