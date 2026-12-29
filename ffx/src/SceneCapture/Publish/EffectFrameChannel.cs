using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes each frame's effect draws, where their vertices lie in the frame's vertex texture, that texture's
// height and the camera FFX drew them with. Layout must match FFXEffectFrameChannel in FFXBridge.
internal sealed unsafe class EffectFrameChannel
{
    public const int MaxDraws = 4096;

    private const string MmfName        = "FFX_UE5_EffectFrames";
    private const uint   RecordCapacity = 8;

    private const int OffsetWriteCount = 0;
    private const int OffsetRecords    = 16;

    private const int OffsetFrameId   = 0;
    private const int OffsetSession   = 4;
    private const int OffsetEntry     = 8;
    private const int OffsetDrawCount = 12;
    private const int OffsetHasCamera = 16;
    private const int OffsetRows      = 20;
    private const int OffsetCamera    = 24;
    private const int OffsetDraws     = 256;

    private static readonly int RecordStride = OffsetDraws + MaxDraws * sizeof(Draw);

    private const int SoftParticleFloats   = 3;
    private const int EffectConstantFloats = EffectShadingConstants.MaxBlocks * EffectShadingConstants.FloatsPerBlock;

    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    private struct Draw
    {
        public uint FirstVertex;
        public uint VertexCount;
        public int  TextureId;
        public uint Effect;
        public uint LayerRun;
        public int  EntryOnBone; // Bot: -1 for none
        public fixed float SoftParticle[SoftParticleFloats];
        public fixed float EffectConstants[EffectConstantFloats];
    }

    private readonly SharedMemoryChannel _channel = new();
    private readonly Draw[] _draws = new Draw[MaxDraws];
    private readonly byte[] _drawBytes = new byte[MaxDraws * sizeof(Draw)];
    private readonly byte[] _cameraBytes = new byte[DrawnCameraBlock.BlockBytes];

    private uint _writeCount;

    public void Open(FhLogger logger) =>
        _channel.Open(MmfName, OffsetRecords + (int)RecordCapacity * RecordStride, MemoryMappedFileAccess.ReadWrite, logger);

    public void Publish(uint frameId, int vertexEntry, uint vertexRows, IReadOnlyList<SceneDrawRecord> records, DrawnCameraBlock camera)
    {
        if (!_channel.IsOpen) return;

        int at = OffsetRecords + (int)(_writeCount % RecordCapacity) * RecordStride;

        _channel.WriteUInt32(at + OffsetFrameId, frameId);
        _channel.WriteUInt32(at + OffsetSession, FfxSession.Id);
        _channel.WriteUInt32(at + OffsetEntry, unchecked((uint)vertexEntry));
        _channel.WriteUInt32(at + OffsetRows, vertexRows);
        _channel.WriteUInt32(at + OffsetDrawCount, (uint)records.Count);
        _channel.WriteUInt32(at + OffsetHasCamera, camera.HasBlock ? 1u : 0u);
        if (camera.HasBlock)
        {
            MemoryMarshal.AsBytes(camera.Block).CopyTo(_cameraBytes);
            _channel.WriteBytes(at + OffsetCamera, _cameraBytes, _cameraBytes.Length);
        }

        for (int index = 0; index < records.Count; index++) _draws[index] = Encode(records[index]);
        MemoryMarshal.AsBytes(_draws.AsSpan(0, records.Count)).CopyTo(_drawBytes);
        _channel.WriteBytes(at + OffsetDraws, _drawBytes, records.Count * sizeof(Draw));

        // Bot: UE5 trusts a record only while WriteCount shows it fully written and not yet being overwritten.
        Thread.MemoryBarrier();
        _channel.WriteUInt32(OffsetWriteCount, ++_writeCount);
    }

    private static Draw Encode(SceneDrawRecord record)
    {
        var draw = new Draw
        {
            FirstVertex = record.FirstVertex,
            VertexCount = record.VertexCount,
            TextureId   = record.TextureId,
            Effect      = EffectBits(record),
            LayerRun    = record.LayerRun,
            EntryOnBone = record.EntryOnBone ?? -1,
        };
        record.SoftParticle?.AsSpan(0, SoftParticleFloats).CopyTo(new Span<float>(draw.SoftParticle, SoftParticleFloats));
        record.EffectConstants?.CopyTo(new Span<float>(draw.EffectConstants, EffectConstantFloats));
        return draw;
    }

    // Bot: Blend bits 0-2, shading model 3-8, screen-space 9, soft-particle present 10, frozen-frame source 14,
    // transition layer 15, depth ignored 17, effect constants present 18, distortion layer 19, the held frame a frame
    // copy samples 20-22, transparent layer 23.
    private static uint EffectBits(SceneDrawRecord record) =>
        (uint)((int)record.Effect.Blend
             | ((int)record.Effect.Variant << 3)
             | (record.Effect.IsScreenSpace ? 1 << 9 : 0)
             | (record.SoftParticle != null ? 1 << 10 : 0)
             | (record.SamplesFrozenFrame ? 1 << 14 : 0)
             | (record.IsTransitionLayer ? 1 << 15 : 0)
             | (record.Effect.IgnoresDepth ? 1 << 17 : 0)
             | (record.EffectConstants != null ? 1 << 18 : 0)
             | (record.IsDistortionLayer ? 1 << 19 : 0)
             | (((int)record.FrameCopySource & 0x7) << 20)
             | (record.IsTransparentLayer ? 1 << 23 : 0));
}
