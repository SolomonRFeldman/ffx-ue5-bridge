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

    private const string MMF_NAME = UiStateLogModule.MMF_NAME;
    private const int MMF_SIZE = UiStateLogModule.MMF_SIZE;

    private const int OFF_FRAME    = 0;
    private const int OFF_DELTA    = 4;
    private const int OFF_VIEW     = 8;
    private const int OFF_PROJ     = 72;
    private const int OFF_VP       = 136;
    private const int OFF_POS      = 200;
    private const int OFF_FWD      = 212;
    private const int OFF_NEARFAR  = 224;
    private const int OFF_FLAGS    = 232;
    private const int OFF_CHARPOS  = 236;
    private const int OFF_SCENE    = 248;

    private const nint ADDR_ACTOR_TABLE = 0x1FC44E4;
    private const nint ACTOR_POS_OFFSET = 0xC;

    private const nint ADDR_SAVE_DATA = 0xD2CA90;
    private const nint SAVEDATA_ROOM_ID = 0x0;
    private const nint SAVEDATA_LAST_ROOM_ID = 0x2;

    private const nint ADDR_BTL = 0xD2A8D0;
    private const nint BTL_BATTLE_STATE = 0x10;
    private const nint BTL_BATTLE_TRIGGER = 0x12;
    private const nint ADDR_TO_BTL_EXEC = 0x133C908;

    private ushort _prev_room_id;
    private byte _prev_battle_state;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _logger.Info("DataSyncModule::init — FFX-UE5 bridge v4");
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

        float chr_x = 0, chr_y = 0, chr_z = 0;
        nint* actorTablePtr = FhUtil.ptr_at<nint>(ADDR_ACTOR_TABLE);
        nint actorArray = *actorTablePtr;
        if (actorArray != 0)
        {
            float* chrPos = (float*)(actorArray + ACTOR_POS_OFFSET);
            chr_x = chrPos[0];
            chr_y = chrPos[1];
            chr_z = chrPos[2];
        }

        byte* saveData = (byte*)FhUtil.ptr_at<byte>(ADDR_SAVE_DATA);
        ushort current_room = *(ushort*)(saveData + SAVEDATA_ROOM_ID);

        byte* btl = (byte*)FhUtil.ptr_at<byte>(ADDR_BTL);
        byte battle_state = *(btl + BTL_BATTLE_STATE);
        byte battle_trigger = *(btl + BTL_BATTLE_TRIGGER);
        uint to_btl_exec = *FhUtil.ptr_at<uint>(ADDR_TO_BTL_EXEC);

        uint scene_event = 0;
        if (current_room != _prev_room_id)
        {
            scene_event = 1;
            _logger.Info($"[FFX-UE5] SCENE: map change {_prev_room_id} -> {current_room}");
            _prev_room_id = current_room;
        }
        if (battle_state != _prev_battle_state)
        {
            if (battle_state != 0 && _prev_battle_state == 0)
            {
                scene_event = 2;
                _logger.Info($"[FFX-UE5] SCENE: battle start (state={battle_state}, trigger={battle_trigger}, exec={to_btl_exec}, room={current_room})");
            }
            else if (battle_state == 0 && _prev_battle_state != 0)
            {
                scene_event = 3;
                _logger.Info($"[FFX-UE5] SCENE: battle end (room={current_room})");
            }
            _prev_battle_state = battle_state;
        }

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
            _accessor.Write(OFF_CHARPOS, chr_x);
            _accessor.Write(OFF_CHARPOS + 4, chr_y);
            _accessor.Write(OFF_CHARPOS + 8, chr_z);
            _accessor.Write(OFF_SCENE, scene_event);
            _accessor.Write(OFF_SCENE + 4, current_room);
            _accessor.Write(OFF_SCENE + 6, battle_state);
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
}
