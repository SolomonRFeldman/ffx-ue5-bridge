using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Assigns content-stable integer ids to the textures bound at draw time - the draw table's
// material identity. Ids are stamped on the texture object as D3D private data (pointer equality
// fails: recycled addresses would inherit dead ids) and deduped by creation-content hash.
internal sealed unsafe class SceneMaterialProbe
{
    private static readonly System.Guid TextureIdStamp = new("7f1a63c4-90db-4d0f-b64a-2f8f5f6f0d21");

    private readonly Dictionary<ulong, int> _idByContentHash = new();
    private readonly object _idLock = new();

    private int _nextTextureId;

    public void OnTextureCreated(Fahrenheit.Events.TextureCreatedEventArgs e)
    {
        if (e.Texture == 0 || e.InitialData.IsEmpty) return;

        ulong hash = 1469598103934665603UL;
        void Mix(ulong value)
        {
            hash ^= value;
            hash *= 1099511628211UL;
        }

        Mix(e.Width);
        Mix(e.Height);
        Mix(e.Format);

        System.ReadOnlySpan<ulong> words =
            System.Runtime.InteropServices.MemoryMarshal.Cast<byte, ulong>(e.InitialData);
        foreach (ulong word in words) Mix(word);
        for (int i = words.Length * 8; i < e.InitialData.Length; i++) Mix(e.InitialData[i]);

        int id;
        lock (_idLock)
        {
            if (!_idByContentHash.TryGetValue(hash, out id))
            {
                id = _nextTextureId++;
                _idByContentHash[hash] = id;
            }
        }

        int stampValue = id;
        System.Guid stampGuid = TextureIdStamp;
        FfxD3D11Calls.D3D11_ID3D11DeviceChild_SetPrivateData(e.Texture)
            .fnptr!(e.Texture, &stampGuid, sizeof(int), &stampValue);
    }

    public int ResolveTextureId(
        ID3D11DeviceContext* deviceContext, ID3D11Device* device, SceneTextureShare textureShare, uint slot = 0)
    {
        if (deviceContext == null) return -1;

        nint shaderResourceView = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetShaderResources(deviceContext)
            .fnptr!(deviceContext, slot, 1, &shaderResourceView);
        if (shaderResourceView == 0) return -1;

        try
        {
            nint resource = 0;
            FfxD3D11Calls.D3D11_ID3D11View_GetResource(shaderResourceView).fnptr!(shaderResourceView, &resource);
            if (resource == 0) return -1;

            try
            {
                System.Guid stampGuid = TextureIdStamp;

                int stampedId = 0;
                uint stampSize = sizeof(int);
                Windows.Win32.Foundation.HRESULT hr = FfxD3D11Calls.D3D11_ID3D11DeviceChild_GetPrivateData(resource)
                    .fnptr!(resource, &stampGuid, &stampSize, &stampedId);
                if (hr == Windows.Win32.Foundation.HRESULT.S_OK && stampSize == sizeof(int))
                {
                    textureShare.EnsureShared(device, deviceContext, resource, stampedId);
                    return stampedId;
                }

                int assignedId;
                lock (_idLock)
                {
                    assignedId = _nextTextureId++;
                }
                FfxD3D11Calls.D3D11_ID3D11DeviceChild_SetPrivateData(resource)
                    .fnptr!(resource, &stampGuid, sizeof(int), &assignedId);
                textureShare.EnsureShared(device, deviceContext, resource, assignedId);
                return assignedId;
            }
            finally
            {
                FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
            }
        }
        finally
        {
            FfxD3D11Calls.ComRelease(shaderResourceView).fnptr!(shaderResourceView);
        }
    }
}
