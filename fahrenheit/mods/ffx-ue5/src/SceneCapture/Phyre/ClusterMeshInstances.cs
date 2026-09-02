using System.Collections.Generic;
using System.Runtime.InteropServices;

using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: Finds the PMeshInstances a cluster registered. The cluster map lists PMesh and PMeshInstance
// objects in one list; an instance is any member whose +0x00 points at another member, because a
// PMesh's own +0x00 is a PArray count word and can never collide with a member pointer.
internal static unsafe class ClusterMeshInstances
{
    private const int InstanceMeshOffset = 0x00; // PMeshInstance.m_mesh
    private const int InstanceNameOffset = 0x2C; // PMeshInstance.m_name

    public static List<(nint Mesh, string Name)> Find(IReadOnlyList<nint> members)
    {
        HashSet<nint> memberSet = new(members);
        List<(nint Mesh, string Name)> instances = new();

        foreach (nint member in members)
        {
            if (!IsPlausible(member)) continue;

            nint mesh = *(nint*)(member + InstanceMeshOffset);
            if (!memberSet.Contains(mesh)) continue;

            instances.Add((mesh, ReadName(member)));
        }

        return instances;
    }

    // Bot: Names read back missing their leading byte ('olySurfaceShape30'); do not match on a literal.
    public static string ReadName(nint instance)
    {
        nint buffer = *(nint*)(instance + InstanceNameOffset);
        return buffer == 0 ? string.Empty : Marshal.PtrToStringAnsi(buffer) ?? string.Empty;
    }
}
