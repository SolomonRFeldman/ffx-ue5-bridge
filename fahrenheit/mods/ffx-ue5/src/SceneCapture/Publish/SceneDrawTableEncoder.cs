using System;
using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Encodes the frame's draw records into the pack texture's header rows - the wire format UE5 parses.
// Row 0: texel 0 = [vertexCount, strideBytes, frameId, drawCount], then three texels per draw, then
// the effect table in the row's slack. Row 1: each draw's effect constants, at the same three texels.
internal sealed unsafe class SceneDrawTableEncoder
{
    private const uint TexelsPerDraw = 3;

    // Bot: Effect blend equations, four draws to a texel, riding in row 0's slack because the flags
    // word has no room. CPU-written only; the pack shader never touches it.
    private const uint EffectsPerTexel = 4;

    private const uint EffectTableTexel = 1 + EffectFrameSharedBuffer.MaxDraws * TexelsPerDraw;

    private const int EffectConstantsRow = 1;

    private int[]? _materialSlots;
    private float[]? _effectTable;
    private float[]? _effectConstants;

    public void EncodeRowZero(
        ID3D11DeviceContext* deviceContext,
        ID3D11Texture2D* packTexture,
        IReadOnlyList<SceneDrawRecord> draws,
        uint vertexCount,
        uint frameId)
    {
        int drawCount = Math.Min(draws.Count, (int)EffectFrameSharedBuffer.MaxDraws);
        int texelCount = 1 + drawCount * (int)TexelsPerDraw;

        // Bot: Per-draw texel 1 is [firstVertex, vertexCount, textureId, flags]; texel 2 carries the
        // material span slot on the way in, and the pack shader replaces it with MaterialColour.
        float[] rowZero = new float[texelCount * 4];
        rowZero[0] = vertexCount;
        rowZero[1] = CanonicalVertex.StrideBytes;
        rowZero[2] = frameId;
        rowZero[3] = drawCount;

        _effectTable ??= new float[EffectFrameSharedBuffer.MaxDraws];
        _effectConstants ??= new float[EffectFrameSharedBuffer.MaxDraws * TexelsPerDraw * 4];

        float[] effectTable = _effectTable;
        float[] effectConstants = _effectConstants;
        int effectConstantDraws = 0;

        for (int i = 0; i < drawCount; i++)
        {
            SceneDrawRecord draw = draws[i];
            int texel = (1 + i * (int)TexelsPerDraw) * 4;

            // Bot: Bits 3-9 FfxMainShader (0 = unknown), 10 alpha threshold present, 11-12 which
            // component of the scalar block carries it, 13-20 the run of its layer kind.
            int flags = ((int)draw.MainShader << 3)
                      | (draw.HasAlphaThreshold ? 1 << 10 : 0)
                      | ((draw.AlphaThresholdComponent & 3) << 11)
                      | (draw.LayerRun << 13);

            rowZero[texel + 0] = draw.FirstVertex;
            rowZero[texel + 1] = draw.VertexCount;
            rowZero[texel + 2] = draw.TextureId;
            rowZero[texel + 3] = flags;

            rowZero[texel + 4] = draw.MaterialSlot;

            // Bot: Blend bits 0-2, shading model 3-8, screen-space 9, soft-particle present 10,
            // the draw's own blend equation 11-13, frozen-frame source 14, transition layer 15,
            // depth ignored 17, effect constants in row 1 18, distortion layer 19, the held frame a
            // frame copy samples 20-22, transparent layer 23.
            effectTable[i] = (int)draw.Effect.Blend
                           | ((int)draw.Effect.Variant << 3)
                           | (draw.Effect.IsScreenSpace ? 1 << 9 : 0)
                           | (draw.HasSoftParticle ? 1 << 10 : 0)
                           | (((int)draw.BlendEquation & 0x7) << 11)
                           | (draw.SamplesFrozenFrame ? 1 << 14 : 0)
                           | (draw.IsTransitionLayer ? 1 << 15 : 0)
                           | (draw.Effect.IgnoresDepth ? 1 << 17 : 0)
                           | (draw.EffectConstants != null ? 1 << 18 : 0)
                           | (draw.IsDistortionLayer ? 1 << 19 : 0)
                           | (((int)draw.FrameCopySource & 0x7) << 20)
                           | (draw.IsTransparentLayer ? 1 << 23 : 0);

            if (draw.EffectConstants != null)
            {
                int constantsStart = i * (int)TexelsPerDraw * 4;
                Array.Clear(effectConstants, constantsStart, (int)TexelsPerDraw * 4);
                draw.EffectConstants.CopyTo(effectConstants, constantsStart);
                effectConstantDraws = i + 1;
            }
        }

        UploadHeaderRegion(deviceContext, packTexture, 0, 0, texelCount, rowZero);

        // Bot: Up to the last draw that has constants; the draws between keep stale texels that their
        // cleared bit 18 tells UE5 not to read.
        if (effectConstantDraws > 0)
        {
            UploadHeaderRegion(deviceContext, packTexture, EffectConstantsRow, 0,
                               effectConstantDraws * (int)TexelsPerDraw, effectConstants);
        }

        // Bot: Whole texels only, so the tail rounds up over draws that do not exist; the consumer
        // stops at drawCount and never reads them.
        int effectTexels = (drawCount + (int)EffectsPerTexel - 1) / (int)EffectsPerTexel;
        if (effectTexels > 0)
        {
            UploadHeaderRegion(deviceContext, packTexture, 0, (int)EffectTableTexel, effectTexels, effectTable);
        }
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

    private static void UploadHeaderRegion(
        ID3D11DeviceContext* deviceContext, ID3D11Texture2D* packTexture,
        int row, int firstTexel, int texelCount, float[] texels)
    {
        var box = new D3D11_BOX
        {
            left = (uint)firstTexel, right = (uint)(firstTexel + texelCount),
            top  = (uint)row, bottom = (uint)row + 1,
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
