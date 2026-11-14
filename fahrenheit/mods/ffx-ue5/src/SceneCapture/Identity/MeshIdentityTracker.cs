using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: Records what FFX knows about each mesh it renders, keyed by the PMesh so a later draw reaches it
// through the mesh segment its draw command names.
internal sealed unsafe class MeshIdentityTracker
{
    // Bot: Phyre::PRendering::PRendererBase::renderMeshInstance. __thiscall, verified by RET 0x10.
    private const int RenderMeshInstanceRva = 0x1B9A90;

    private const int MeshOffset = 0x00;   // PMeshInstance::m_mesh
    private const int NameOffset = 0x2C;   // PMeshInstance::m_name

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_RenderMeshInstance(
        nint ptrThis, nint ptrInstance, nint ptrMaterialSet, int instanceSegment, int passId);

    private readonly FhLogger _logger;
    private readonly MeshGeometryIdentity _geometry;

    // Bot: Looked up once; see RenderingHooksModule.
    private d_RenderMeshInstance? _renderMeshInstanceNext;

    public MeshIdentityTracker(FhLogger logger, MeshGeometryIdentity geometry)
    {
        _logger   = logger;
        _geometry = geometry;
    }

    public bool Install(FhModule owner)
    {
        if (Handle.hook(owner, h_render_mesh_instance)) return true;

        _logger.Warning("renderMeshInstance hook failed; captured draws stay anonymous.");
        return false;
    }

    private static FhCallHandle<d_RenderMeshInstance> Handle
        => new(new FhCallLocation("FFX.exe", RenderMeshInstanceRva));

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_render_mesh_instance(
        nint ptrThis, nint ptrInstance, nint ptrMaterialSet, int instanceSegment, int passId)
    {
        Record(ptrInstance);

        (_renderMeshInstanceNext ??= Handle.chain_from(h_render_mesh_instance)
              .fnptr!)(ptrThis, ptrInstance, ptrMaterialSet, instanceSegment, passId);
    }

    private void Record(nint instance)
    {
        if (!IsPlausible(instance)) return;

        // Bot: Resolve on the PMesh: skinned actors render through clones that are not cluster members,
        // but every clone points back at its cluster's one PMesh.
        nint mesh = *(nint*)(instance + MeshOffset);
        if (!IsPlausible(mesh)) return;

        // Bot: Not cached - the cluster is what tells a live claim on a recycled address from a
        // stale one.
        string cluster = ClusterSourceMap.Shared.TryGetSource(mesh, out string? path) ? path : "<unresolved>";
        _geometry.Describe(mesh, cluster, ReadName(instance));
    }

    // Bot: Names read back missing their leading byte ('olySurfaceShape30'); do not match on a literal.
    private static string ReadName(nint instance)
    {
        nint buffer = *(nint*)(instance + NameOffset);
        return buffer == 0 ? string.Empty : Marshal.PtrToStringAnsi(buffer) ?? string.Empty;
    }
}
