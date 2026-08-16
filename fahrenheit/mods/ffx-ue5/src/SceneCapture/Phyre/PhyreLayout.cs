using System.Diagnostics;

using Fahrenheit;

using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: Reads Phyre's runtime data layout: struct strides from the class descriptors, and PArray/PSharray
// headers. Phyre builds descriptors at startup, so the sizes only exist in a live process - they read
// as zero in the static image, which is why they are not in Fahrenheit's generated types.
internal sealed unsafe class PhyreLayout
{
    // Bot: Class descriptor RVAs, from Fahrenheit's peinterop.cs.
    private const int PMeshSegmentDescriptorRva     = 0x899330;
    private const int PDataBlockDescriptorRva       = 0x8B1250;
    private const int PDataBlockBufferDescriptorRva = 0x8B11B8;

    // Bot: PClassDescriptor opens with PType - vftable(4), PHashEntryConst(0x14), type_name(4) - so the
    // name pointer sits at +0x18 and the size at +0x1C.
    private const int TypeNameOffset = 0x18;
    private const int TypeSizeOffset = 0x1C;

    private const uint MaxElementsPerArray = 4096;

    private readonly FhLogger _logger;
    private readonly nint _moduleBase;

    public PhyreLayout(FhLogger logger)
    {
        _logger     = logger;
        _moduleBase = Process.GetCurrentProcess().MainModule?.BaseAddress ?? 0;
    }

    public int MeshSegmentStride     => TypeSize(PMeshSegmentDescriptorRva,     "PMeshSegment");
    public int DataBlockStride       => TypeSize(PDataBlockDescriptorRva,       "PDataBlockD3D11");
    public int DataBlockBufferStride => TypeSize(PDataBlockBufferDescriptorRva, "PDataBlockBufferD3D11");

    /// <summary>Bot: How many elements an array header claims, without requiring its storage to be valid.</summary>
    public static uint ArrayCount(nint array)
    {
        if (!IsPlausible(array)) return 0;

        // Bot: Measured: the top bit of m_count is a flag - a single-element array reads 0x80000001.
        uint count = *(uint*)array & 0x7FFFFFFF;
        return count > MaxElementsPerArray ? 0 : count;
    }

    /// <summary>Bot: An array header with usable storage behind it.</summary>
    public static bool TryReadArray(nint array, out nint elements, out uint count)
    {
        elements = 0;
        count    = ArrayCount(array);

        if (count == 0) return false;

        elements = *(nint*)(array + sizeof(uint));
        if (!IsPlausible(elements))
        {
            count = 0;
            return false;
        }

        return true;
    }

    private int TypeSize(int descriptorRva, string expectedName)
    {
        if (_moduleBase == 0) return -1;

        nint descriptor = _moduleBase + descriptorRva;
        int size = *(int*)(descriptor + TypeSizeOffset);

        if (size is <= 0 or > 0x1000)
        {
            _logger.Warning(
                $"[phyre-layout] {expectedName} descriptor at 0x{descriptor:X8} reports size 0x{size:X}; " +
                "descriptor address or PType layout is wrong.");
            return -1;
        }

        return size;
    }
}
