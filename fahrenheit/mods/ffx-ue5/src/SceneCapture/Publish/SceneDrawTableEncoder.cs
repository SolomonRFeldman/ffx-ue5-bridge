using System;
using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Encodes the frame's draw records into row 0 of the pack texture - the wire format UE5 parses.
// Texel 0 = [vertexCount, strideBytes, frameSerial, drawCount], then three texels per draw, then the
// anim/effect/segmentId tables and the scene generation in the row's slack.
internal sealed unsafe class SceneDrawTableEncoder
{
    private const uint TexelsPerDraw = 3;

    // Bot: CHR_TEXTURE_ANIMATION layers live in their own table rather than inflating every draw -
    // only a few draws use them. Draws point at it through flags bits 16-23; 0 means no layers.
    // 7 bits of slot index in the flags word, so 127 slots; bit 23 carries the discard flag.
    private const uint MaxAnimSlots = 127;
    private const uint TexelsPerAnimSlot = 10;

    // Bot: Effect blend equations, four draws to a texel, riding in row 0's slack because the flags
    // word is full to bit 23. CPU-written only; the pack shader never touches it.
    private const uint EffectsPerTexel = 4;

    // Bot: Which PMesh segment each draw is, four to a texel, after the effect table.
    private const uint SegmentIdsPerTexel = 4;

    public const uint AnimTableTexel = 1 + SceneGeometrySharedBuffer.MaxDraws * TexelsPerDraw;

    private const uint EffectTableTexel = AnimTableTexel + MaxAnimSlots * TexelsPerAnimSlot;
    private const uint SegmentIdTableTexel = EffectTableTexel + SceneGeometrySharedBuffer.MaxDraws / EffectsPerTexel;
    private const uint SceneGenerationTexel = SegmentIdTableTexel + SceneGeometrySharedBuffer.MaxDraws / SegmentIdsPerTexel;

    private const uint BackdropDepthTexel = SceneGenerationTexel + 1;

    private int[]? _materialSlots;

    // Per draw: which anim table slot the draw uses, -1 for none. All reused across frames.
    private int[]? _animSlots;
    private float[]? _animTable;
    private float[]? _effectTable;
    private float[]? _segmentIdTable;

    public void EncodeRowZero(
        ID3D11DeviceContext* deviceContext,
        ID3D11Texture2D* packTexture,
        IReadOnlyList<SceneDrawRecord> draws,
        uint vertexCount,
        uint frameSerial,
        int sceneGeneration,
        BackdropDepth backdropDepth)
    {
        int drawCount = Math.Min(draws.Count, (int)SceneGeometrySharedBuffer.MaxDraws);
        int texelCount = 1 + drawCount * (int)TexelsPerDraw;

        // Bot: Per-draw texel 1 is [firstVertex, vertexCount, textureId, flags]; texel 2 carries the
        // material span slot on the way in, and the pack shader replaces it with MaterialColour.
        float[] rowZero = new float[texelCount * 4];
        rowZero[0] = vertexCount;
        rowZero[1] = CanonicalVertex.StrideBytes;
        rowZero[2] = frameSerial;
        rowZero[3] = drawCount;

        _animTable ??= new float[MaxAnimSlots * TexelsPerAnimSlot * 4];
        _effectTable ??= new float[SceneGeometrySharedBuffer.MaxDraws];
        _segmentIdTable ??= new float[SceneGeometrySharedBuffer.MaxDraws];
        if (_animSlots == null || _animSlots.Length < drawCount) _animSlots = new int[drawCount];

        float[] animTable = _animTable;
        float[] effectTable = _effectTable;
        float[] segmentIdTable = _segmentIdTable;
        int animSlotCount = 0;

        for (int i = 0; i < drawCount; i++)
        {
            SceneDrawRecord draw = draws[i];
            int texel = (1 + i * (int)TexelsPerDraw) * 4;

            int animSlot = -1;
            if (draw.AnimTextureIds != null && animSlotCount < MaxAnimSlots)
            {
                animSlot = animSlotCount++;

                // Bot: Texels 0-1 are the layer texture ids; the pack shader fills 2-9 from cb0.
                int animTexel = animSlot * (int)TexelsPerAnimSlot * 4;
                for (int layer = 0; layer < SceneGeometrySharedBuffer.AnimLayerCount; layer++)
                    animTable[animTexel + layer] = draw.AnimTextureIds[layer];
            }
            _animSlots[i] = animSlot;

            // Bot: Bits 0-1 blend mode, 2 has vertex color, 3-9 FfxMainShader (0 = unknown). Bit 14
            // reclaimed from ALPHA_ENABLED; the stride check rejects stale pairs.
            int flags = (int)draw.BlendMode | (draw.HasColor ? 4 : 0) | ((int)draw.MainShader << 3)
                      | (draw.HasAlphaThreshold ? 1 << 10 : 0)
                      | ((draw.AlphaThresholdComponent & 3) << 11)
                      | (draw.AlphaBlending ? 1 << 13 : 0)
                      | (draw.StaticGeometry ? 1 << 14 : 0)
                      | (draw.DoubleSided ? 1 << 15 : 0)
                      | (((animSlot + 1) & 0x7F) << 16)
                      | (draw.Discards ? 1 << 23 : 0);

            rowZero[texel + 0] = draw.FirstVertex;
            rowZero[texel + 1] = draw.VertexCount;
            rowZero[texel + 2] = draw.TextureId;
            rowZero[texel + 3] = flags;

            rowZero[texel + 4] = draw.MaterialSlot;

            segmentIdTable[i] = draw.SegmentId;

            // Bot: Blend bits 0-2, shading model 3-8, screen-space 9, soft-particle present 10,
            // the draw's own blend equation 11-13 (read separately - a backdrop has no model).
            effectTable[i] = (int)draw.Effect.Blend
                           | ((int)draw.Effect.Variant << 3)
                           | (draw.Effect.IsScreenSpace ? 1 << 9 : 0)
                           | (draw.HasSoftParticle ? 1 << 10 : 0)
                           | (((int)draw.BlendEquation & 0x7) << 11);
        }

        UploadRowZeroRegion(deviceContext, packTexture, 0, texelCount, rowZero);

        if (animSlotCount > 0)
        {
            UploadRowZeroRegion(
                deviceContext, packTexture, (int)AnimTableTexel, animSlotCount * (int)TexelsPerAnimSlot, animTable);
        }

        // Bot: Whole texels only, so the tail rounds up over draws that do not exist; the consumer
        // stops at drawCount and never reads them.
        int effectTexels = (drawCount + (int)EffectsPerTexel - 1) / (int)EffectsPerTexel;
        if (effectTexels > 0)
        {
            UploadRowZeroRegion(deviceContext, packTexture, (int)EffectTableTexel, effectTexels, effectTable);
        }

        int segmentIdTexels = (drawCount + (int)SegmentIdsPerTexel - 1) / (int)SegmentIdsPerTexel;
        if (segmentIdTexels > 0)
        {
            UploadRowZeroRegion(deviceContext, packTexture, (int)SegmentIdTableTexel, segmentIdTexels, segmentIdTable);
        }

        UploadRowZeroRegion(deviceContext, packTexture, (int)SceneGenerationTexel, 1, [ sceneGeneration, 0, 0, 0 ]);

        UploadRowZeroRegion(
            deviceContext, packTexture, (int)BackdropDepthTexel, 1,
            [ backdropDepth.A, backdropDepth.B, backdropDepth.HasValues ? 1.0f : 0.0f, 0.0f ]);
    }

    public void UploadMaterialSlots(
        ID3D11DeviceContext* deviceContext,
        SceneMaterialColourCapture materialColours,
        IReadOnlyList<SceneDrawRecord> draws)
    {
        int drawCount = Math.Min(draws.Count, (int)SceneGeometrySharedBuffer.MaxDraws);
        if (drawCount == 0) return;

        if (_materialSlots == null || _materialSlots.Length < drawCount) _materialSlots = new int[drawCount];

        for (int i = 0; i < drawCount; i++) _materialSlots[i] = draws[i].MaterialSlot;

        fixed (int* slots = _materialSlots)
        {
            materialColours.UpdateSlots(deviceContext, slots, (uint)drawCount);
        }

        // Bot: EncodeRowZero fills _animSlots while building row 0, so it always runs before this.
        if (_animSlots == null || _animSlots.Length < drawCount) return;

        fixed (int* slots = _animSlots)
        {
            materialColours.UpdateAnimSlots(deviceContext, slots, (uint)drawCount);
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
