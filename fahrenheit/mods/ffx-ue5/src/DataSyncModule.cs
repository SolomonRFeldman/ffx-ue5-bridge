using System.IO;
using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Logs scene transitions (map changes, battle start/end) observed in native game state.
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class DataSyncModule : FhModule
{
    private const nint ADDR_SAVE_DATA = 0xD2CA90;
    private const nint SAVEDATA_ROOM_ID = 0x0;

    private const nint ADDR_BTL = 0xD2A8D0;
    private const nint BTL_BATTLE_STATE = 0x10;
    private const nint BTL_BATTLE_TRIGGER = 0x12;
    private const nint ADDR_TO_BTL_EXEC = 0x133C908;

    private ushort _prev_room_id;
    private byte _prev_battle_state;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        if (FhGlobal.game_id is not (FhGameId.FFX or FhGameId.FFX2))
            return;

        byte* saveData = (byte*)FhUtil.ptr_at<byte>(ADDR_SAVE_DATA);
        ushort current_room = *(ushort*)(saveData + SAVEDATA_ROOM_ID);

        byte* btl = (byte*)FhUtil.ptr_at<byte>(ADDR_BTL);
        byte battle_state = *(btl + BTL_BATTLE_STATE);
        byte battle_trigger = *(btl + BTL_BATTLE_TRIGGER);
        uint to_btl_exec = *FhUtil.ptr_at<uint>(ADDR_TO_BTL_EXEC);

        if (current_room != _prev_room_id)
        {
            _logger.Info($"[FFX-UE5] SCENE: map change {_prev_room_id} -> {current_room}");
            _prev_room_id = current_room;
        }
        if (battle_state != _prev_battle_state)
        {
            if (battle_state != 0 && _prev_battle_state == 0)
            {
                _logger.Info($"[FFX-UE5] SCENE: battle start (state={battle_state}, trigger={battle_trigger}, exec={to_btl_exec}, room={current_room})");
            }
            else if (battle_state == 0 && _prev_battle_state != 0)
            {
                _logger.Info($"[FFX-UE5] SCENE: battle end (room={current_room})");
            }
            _prev_battle_state = battle_state;
        }
    }
}
