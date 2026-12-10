using System.Runtime.InteropServices;
using System.Text;

using Fahrenheit;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads FFX's PS2-style "CD" files by (module, index) as CDfileSize_PC does, through FFX's name table
// (FUN_00a42c00) and sceOpen, so modded files apply. Game thread only: the path builder shares a buffer.
internal static unsafe class CdFiles
{
    // Bot: Pointer to s16 per-module base indices, read by FUN_0076c510 (select module).
    private const nint ModuleBasesRva = 0x1F10C6C;
    private const int  FileNameRva    = 0x642C00;
    private const int  FileSizeRva    = 0x22F760;
    // Bot: What sceRead (0x62FC00) wraps; sceRead itself always returns 0.
    private const int  FileReadRva    = 0x279800;

    private const int OpenRead = 1;

    // Bot: Size FFX itself treats as an empty slot (FUN_0082a4c0, FUN_0082a6e0).
    private const int EmptyFileBytes = 0x10;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate byte* d_FileName(int globalIndex);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_FileSize(void* handle);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_FileRead(void* handle, void* destination, int bytes);

    private static FhCallHandle<d_FileName> FileName => new(new FhCallLocation("FFX.exe", FileNameRva));
    private static FhCallHandle<d_FileSize> FileSize => new(new FhCallLocation("FFX.exe", FileSizeRva));
    private static FhCallHandle<d_FileRead> FileRead => new(new FhCallLocation("FFX.exe", FileReadRva));

    public static string Path(int module, int index) => Marshal.PtrToStringAnsi((nint)FileName.fnptr!(ModuleBases[module] + index))!;

    // Bot: Modules number their files consecutively, each starting where the one before ends.
    public static int FileCount(int module) => ModuleBases[module + 1] - ModuleBases[module];

    private static short* ModuleBases => (short*)*FhUtil.ptr_at<nint>(ModuleBasesRva);

    // Bot: Null for FFX's empty-slot file or no file at all, as CDfileSize_PC treats both. The caller
    // frees the data with NativeMemory.AlignedFree.
    public static byte* Read(string path, out int length)
    {
        length = 0;

        byte[] pathBytes = Encoding.ASCII.GetBytes(path + '\0');
        void*  handle;
        fixed (byte* pathPtr = pathBytes) handle = FfxCall.sceOpen.fnptr!(pathPtr, OpenRead);
        if (handle == null) return null;

        try
        {
            int size = FileSize.fnptr!(handle);
            if (size <= EmptyFileBytes) return null;

            byte* data = (byte*)NativeMemory.AlignedAlloc((nuint)size, 16);
            FileRead.fnptr!(handle, data, size);
            length = size;
            return data;
        }
        finally
        {
            FfxCall.sceClose.fnptr!(handle);
        }
    }
}
