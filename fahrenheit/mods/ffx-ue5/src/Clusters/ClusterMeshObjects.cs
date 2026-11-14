using System.Collections.Generic;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Lists the PMesh and PMeshInstance objects a fixed-up cluster holds, through the game's own instance
// list filter. Offsets and RVAs from Fahrenheit's petypes.cs/peinterop.cs.
internal static unsafe class ClusterMeshObjects
{
    private const int ClusterInstanceListsOffset   = 0x1C; // PCluster: head of its PInstanceList ring
    private const int InstanceListDescriptorOffset = 0x2C; // PInstanceList::ptr_class_descriptor
    private const int DescriptorParentOffset       = 0x40; // PClassDescriptor::m_parent

    private const int PMeshDescriptorRva         = 0x899C80;
    private const int PMeshInstanceDescriptorRva = 0x8A7228;

    // Bot: +64F30 is the PTexture2D instantiation, but the filter matches against the descriptor the caller
    // passes in (+659E0 compares the list's +0x2C with the filter's +0x1C, then walks m_parent), so it serves any type.
    private const int InstanceListFilterRva = 0x64F30;

    // Bot: The struct +64F30 fills. object_size is a byte stride (PType.type_size), not an element count.
    [StructLayout(LayoutKind.Sequential, Size = 0x20)]
    private struct FilteredInstanceList
    {
        public nint ObjectBase;
        public int  Unknown04;
        public int  ObjectSize;
        public int  ObjectCount;
        public int  Unknown10;
        public nint InstanceList;
        public nint InstanceListNext;
        public nint ClassDescriptor;
    }

    public static List<nint> Of(nint cluster)
    {
        List<nint> objects = new();
        Collect(cluster, (nint)FhUtil.ptr_at<byte>(PMeshDescriptorRva),         objects);
        Collect(cluster, (nint)FhUtil.ptr_at<byte>(PMeshInstanceDescriptorRva), objects);
        return objects;
    }

    // Bot: The filter skips leading free slots only, so a later entry may be a hole. Harmless here - it maps a
    // pointer nothing asks about - but this is not a reliable census.
    private static void Collect(nint cluster, nint descriptor, List<nint> objects)
    {
        var filter = (delegate* unmanaged[Thiscall]<FilteredInstanceList*, void>)FhUtil.ptr_at<byte>(InstanceListFilterRva);
        nint head  = cluster + ClusterInstanceListsOffset;

        for (nint list = *(nint*)head; list != 0 && list != head; list = *(nint*)list)
        {
            if (!DerivesFrom(*(nint*)(list + InstanceListDescriptorOffset), descriptor)) continue;

            FilteredInstanceList filtered = new() { InstanceList = list, InstanceListNext = list, ClassDescriptor = descriptor };
            filter(&filtered);

            for (int i = 0; i < filtered.ObjectCount; i++)
            {
                nint phyreObject = filtered.ObjectBase + (nint)filtered.ObjectSize * i;
                if (phyreObject != 0) objects.Add(phyreObject);
            }
        }
    }

    private static bool DerivesFrom(nint descriptor, nint target)
    {
        for (nint d = descriptor; d != 0; d = *(nint*)(d + DescriptorParentOffset))
        {
            if (d == target) return true;
        }

        return false;
    }
}
