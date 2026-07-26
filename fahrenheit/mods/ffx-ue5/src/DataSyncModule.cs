using System;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Numerics;
using System.Runtime.CompilerServices;
using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class DataSyncModule : FhModule
{
    private uint _frame_counter;
    private MemoryMappedFile? _mmf;
    private MemoryMappedViewAccessor? _accessor;

    private const string MMF_NAME = "FFX_UE5_Data";
    private const int MMF_SIZE = 256;

    private const int OFF_FRAME    = 0;
    private const int OFF_DELTA    = 4;
    private const int OFF_VIEW     = 8;
    private const int OFF_PROJ     = 72;
    private const int OFF_VP       = 136;
    private const int OFF_POS      = 200;
    private const int OFF_FWD      = 212;
    private const int OFF_NEARFAR  = 224;
    private const int OFF_FLAGS    = 232;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _logger.Info("DataSyncModule::init — FFX-UE5 bridge v3");
        _logger.Info($"  MMF name={MMF_NAME} size={MMF_SIZE}");

        try
        {
            _mmf = MemoryMappedFile.CreateOrOpen(MMF_NAME, MMF_SIZE);
            _accessor = _mmf.CreateViewAccessor(0, MMF_SIZE, MemoryMappedFileAccess.Write);
            _logger.Info("  Memory-mapped file created OK");
        }
        catch (Exception ex)
        {
            _logger.Warning($"  Failed to create MMF: {ex.Message}");
        }

        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        _frame_counter++;

        if (FhGlobal.game_id is not (FhGameId.FFX or FhGameId.FFX2))
            return;

        float* view = FhUtil.ptr_at<float>(0x1F11440);
        float* proj = FhUtil.ptr_at<float>(0x1F11480);

        if (_frame_counter <= 5)
        {
            _logger.Info($"[FFX-UE5] #{_frame_counter} View[0..3]  = {FormatRow(view, 0)}");
            _logger.Info($"[FFX-UE5] #{_frame_counter} View[4..7]  = {FormatRow(view, 4)}");
            _logger.Info($"[FFX-UE5] #{_frame_counter} View[8..11] = {FormatRow(view, 8)}");
            _logger.Info($"[FFX-UE5] #{_frame_counter} View[12..15]= {FormatRow(view, 12)}");
            _logger.Info($"[FFX-UE5] #{_frame_counter} Proj[0..3]  = {FormatRow(proj, 0)}");
            _logger.Info($"[FFX-UE5] #{_frame_counter} Proj[4..7]  = {FormatRow(proj, 4)}");
            _logger.Info($"[FFX-UE5] #{_frame_counter} Proj[8..11] = {FormatRow(proj, 8)}");
            _logger.Info($"[FFX-UE5] #{_frame_counter} Proj[12..15]= {FormatRow(proj, 12)}");
        }

        float pos_x = -(view[0] * view[12] + view[1] * view[13] + view[2] * view[14]);
        float pos_y = -(view[4] * view[12] + view[5] * view[13] + view[6] * view[14]);
        float pos_z = -(view[8] * view[12] + view[9] * view[13] + view[10] * view[14]);
        float fwd_x = view[8];
        float fwd_y = view[9];
        float fwd_z = view[10];
        float fwd_len = MathF.Sqrt(fwd_x * fwd_x + fwd_y * fwd_y + fwd_z * fwd_z);
        if (fwd_len > 0.001f) { fwd_x /= fwd_len; fwd_y /= fwd_len; fwd_z /= fwd_len; }

        float near_val = 0, far_val = 0;
        uint cbuffer_count = *FhUtil.ptr_at<uint>(0x838E10);
        if (cbuffer_count >= 98)
        {
            float* cbuffer = FhUtil.ptr_at<float>(0x8E829C);
            near_val = cbuffer[96];
            far_val = cbuffer[97];
        }

        uint flags = *FhUtil.ptr_at<uint>(0x1F114F4);

        float ue_x = -pos_z * 0.01f;
        float ue_y = pos_x * 0.01f;
        float ue_z = -pos_y * 0.01f;

        _logger.Info($"[FFX-UE5] #{_frame_counter} FFX X={pos_x:F1} Y={pos_y:F1} Z={pos_z:F1} -> UE X={ue_x:F3} Y={ue_y:F3} Z={ue_z:F3}");

        if (_accessor != null)
        {
            _accessor.Write(OFF_FRAME, _frame_counter);
            _accessor.Write(OFF_DELTA, e.delta);

            for (int i = 0; i < 16; i++) _accessor.Write(OFF_VIEW + i * 4, view[i]);
            for (int i = 0; i < 16; i++) _accessor.Write(OFF_PROJ + i * 4, proj[i]);

            Matrix4x4 viewM = ReadMatrix(view);
            Matrix4x4 projM = ReadMatrix(proj);
            Matrix4x4 vp = Matrix4x4.Multiply(viewM, projM);
            for (int i = 0; i < 16; i++)
            {
                float val = Unsafe.Add(ref Unsafe.As<Matrix4x4, float>(ref vp), i);
                _accessor.Write(OFF_VP + i * 4, val);
            }

            _accessor.Write(OFF_POS, pos_x);
            _accessor.Write(OFF_POS + 4, pos_y);
            _accessor.Write(OFF_POS + 8, pos_z);
            _accessor.Write(OFF_FWD, fwd_x);
            _accessor.Write(OFF_FWD + 4, fwd_y);
            _accessor.Write(OFF_FWD + 8, fwd_z);
            _accessor.Write(OFF_NEARFAR, near_val);
            _accessor.Write(OFF_NEARFAR + 4, far_val);
            _accessor.Write(OFF_FLAGS, flags);
        }
    }

    private static Matrix4x4 ReadMatrix(float* p)
    {
        Matrix4x4 m = default;
        m.M11 = p[0];  m.M12 = p[1];  m.M13 = p[2];  m.M14 = p[3];
        m.M21 = p[4];  m.M22 = p[5];  m.M23 = p[6];  m.M24 = p[7];
        m.M31 = p[8];  m.M32 = p[9];  m.M33 = p[10]; m.M34 = p[11];
        m.M41 = p[12]; m.M42 = p[13]; m.M43 = p[14]; m.M44 = p[15];
        return m;
    }

    private static string FormatRow(float* p, int offset)
    {
        return $"({p[offset]:F6}, {p[offset + 1]:F6}, {p[offset + 2]:F6}, {p[offset + 3]:F6})";
    }
}
