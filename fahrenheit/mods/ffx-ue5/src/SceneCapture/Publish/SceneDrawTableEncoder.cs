using System;
using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Encodes the frame's draw records into row 0 of the pack texture - the wire format UE5 parses.
// Texel 0 = [vertexCount, strideBytes, frameSerial, drawCount], then three texels per draw, then the
// effect table and the backdrop depth mapping in the row's slack.
internal sealed unsafe class SceneDrawTableEncoder
{
    private const uint TexelsPerDraw = 3;

    // Bot: Effect blend equations, four draws to a texel, riding in row 0's slack because the flags
    // word has no room. CPU-written only; the pack shader never touches it.
    private const uint EffectsPerTexel = 4;

    private const uint EffectTableTexel = 1 + EffectFrameSharedBuffer.MaxDraws * TexelsPerDraw;

    private const uint BackdropDepthTexel = EffectTableTexel + EffectFrameSharedBuffer.MaxDraws / EffectsPerTexel;

    private int[]? _materialSlots;
    private float[]? _effectTable;

    public void EncodeRowZero(
        ID3D11DeviceContext* deviceContext,
        ID3D11Texture2D* packTexture,
        IReadOnlyList<SceneDrawRecord> draws,
        uint vertexCount,
        uint frameSerial,
        BackdropDepth backdropDepth)
    {
        int drawCount = Math.Min(draws.Count, (int)EffectFrameSharedBuffer.MaxDraws);
        int texelCount = 1 + drawCount * (int)TexelsPerDraw;

        // Bot: Per-draw texel 1 is [firstVertex, vertexCount, textureId, flags]; texel 2 carries the
        // material span slot on the way in, and the pack shader replaces it with MaterialColour.
        float[] rowZero = new float[texelCount * 4];
        rowZero[0] = vertexCount;
        rowZero[1] = CanonicalVertex.StrideBytes;
        rowZero[2] = frameSerial;
        rowZero[3] = drawCount;

        _effectTable ??= new float[EffectFrameSharedBuffer.MaxDraws];

        float[] effectTable = _effectTable;

        for (int i = 0; i < drawCount; i++)
        {
            SceneDrawRecord draw = draws[i];
            int texel = (1 + i * (int)TexelsPerDraw) * 4;

            // Bot: Bits 3-9 FfxMainShader (0 = unknown), 10 alpha threshold present, 11-12 which
            // component of the scalar block carries it.
            int flags = ((int)draw.MainShader << 3)
                      | (draw.HasAlphaThreshold ? 1 << 10 : 0)
                      | ((draw.AlphaThresholdComponent & 3) << 11);

            rowZero[texel + 0] = draw.FirstVertex;
            rowZero[texel + 1] = draw.VertexCount;
            rowZero[texel + 2] = draw.TextureId;
            rowZero[texel + 3] = flags;

            rowZero[texel + 4] = draw.MaterialSlot;

            // Bot: Blend bits 0-2, shading model 3-8, screen-space 9, soft-particle present 10,
            // the draw's own blend equation 11-13 (read separately - a backdrop has no model).
            effectTable[i] = (int)draw.Effect.Blend
                           | ((int)draw.Effect.Variant << 3)
                           | (draw.Effect.IsScreenSpace ? 1 << 9 : 0)
                           | (draw.HasSoftParticle ? 1 << 10 : 0)
                           | (((int)draw.BlendEquation & 0x7) << 11);
        }

        UploadRowZeroRegion(deviceContext, packTexture, 0, texelCount, rowZero);

        // Bot: Whole texels only, so the tail rounds up over draws that do not exist; the consumer
        // stops at drawCount and never reads them.
        int effectTexels = (drawCount + (int)EffectsPerTexel - 1) / (int)EffectsPerTexel;
        if (effectTexels > 0)
        {
            UploadRowZeroRegion(deviceContext, packTexture, (int)EffectTableTexel, effectTexels, effectTable);
        }

        UploadRowZeroRegion(
            deviceContext, packTexture, (int)BackdropDepthTexel, 1,
            [ backdropDepth.A, backdropDepth.B, backdropDepth.HasValues ? 1.0f : 0.0f, 0.0f ]);
    }

    public void UploadMaterialSlots(
        ID3D11DeviceContext* deviceContext,
        SceneMaterialColourCapture materialColours,
        IReadOnlyList<SceneDrawRecord> draws)
    {
        int drawCount = Math.Min(draws.Count, (int)EffectFrameSharedBuffer.MaxDraws);
        if (drawCount == 0) return;

        if (_materialSlots == null || _materialSlots.Length < drawCount) _materialSlots = new int[drawCount];

        for (int i = 0; i < drawCount; i++) _materialSlots[i] = draws[i].MaterialSlot;

        fixed (int* slots = _materialSlots)
        {
            materialColours.UpdateSlots(deviceContext, slots, (uint)drawCount);
        }
    }

    private static void UploadRowZeroRegion(
        ID3D11DeviceContext* deviceContext, ID3D11Texture2D* packTexture,
        int firstTexel, int texelCount, float[] texels)
    {
        var box = new D3D11_BOX
        {
            left = (uint)firstTexel, right = (uint)(firstTexel + texelCount),
            top  = 0, bottom = 1,
            front = 0, back = 1,
        };

        uint bytes = (uint)texelCount * 16;
        fixed (float* pointer = texels)
        {
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
                .fnptr!(deviceContext, (ID3D11Resource*)packTexture, 0, &box, pointer, bytes, bytes);
        }
    }
}
