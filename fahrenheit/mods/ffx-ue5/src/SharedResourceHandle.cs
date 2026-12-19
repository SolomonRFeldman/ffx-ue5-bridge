using System;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Exports a D3D11 resource as a named NT handle that another process can open by name.
//
// The name lives only as long as a handle to it stays open, so the caller owns the returned handle:
// hold it for as long as consumers may open the name, and Close it when the resource is discarded.
internal static unsafe class SharedResourceHandle
{
    private const uint GenericAllAccess = 0x10000000;

    private static readonly Guid IID_IDXGIResource1 = new("30961379-4609-4a41-998e-54fe567ee0c1");

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool CloseHandle(nint handle);

    public static bool TryExport(ID3D11Resource* resource, string sharedName, out nint handle, out HRESULT result)
    {
        handle = 0;
        result = HRESULT.S_OK;

        Guid iid = IID_IDXGIResource1;
        void* dxgiResource = null;
        int queryResult = FfxD3D11Calls.ComQueryInterface((nint)resource).fnptr!((nint)resource, &iid, &dxgiResource);
        if (queryResult < 0 || dxgiResource == null)
        {
            result = (HRESULT)queryResult;
            return false;
        }

        nint exported = 0;
        fixed (char* name = sharedName)
        {
            result = FfxD3D11Calls.DXGI_IDXGIResource1_CreateSharedHandle((nint)dxgiResource)
                .fnptr!((nint)dxgiResource, 0, GenericAllAccess, name, &exported);
        }
        FfxD3D11Calls.ComRelease((nint)dxgiResource).fnptr!((nint)dxgiResource);

        if (result != HRESULT.S_OK || exported == 0) return false;

        handle = exported;
        return true;
    }

    public static void Close(nint handle)
    {
        if (handle != 0) CloseHandle(handle);
    }
}
