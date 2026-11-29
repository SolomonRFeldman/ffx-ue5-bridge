using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Loads a save slot with no load screen. It opens Fahrenheit's load mode the way the title's Load Game does
// (SaveDataToLoad, which Fahrenheit replaces) and picks the slot at once through FhApi.Saves, which reads the slot of
// the active save set into the save buffer, checks its CRC and queues the mods' local state. Then it does what the
// Load screen does next (FUN_008b15d0's load state): copy the buffer into save data and apply its settings, where
// Fahrenheit loads the local state. The room jump with a negative room (FUN_0088ea60) goes to the save's room.
internal static unsafe class SaveSlotLoader
{
    private const nint SaveBufferRva = 0x1197F70; // Bot: DAT_01597f70; the save data starts 0x40 in, after its header
    private const int  SavedRoom     = -1;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_Action();

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_CopyIntoSaveData(void* saveData, byte* buffer);

    private static FhCallHandle<d_Action>           EnterLoadMode    => new(new FhCallLocation("FFX.exe", 0x248760));
    private static FhCallHandle<d_CopyIntoSaveData> CopyIntoSaveData => new(new FhCallLocation("FFX.exe", 0x4B54A0));
    private static FhCallHandle<d_Action>           ApplyScreenMode  => new(new FhCallLocation("FFX.exe", 0x4724F0));
    private static FhCallHandle<d_Action>           ApplyVibration   => new(new FhCallLocation("FFX.exe", 0x4724A0));

    public static bool TryLoad(int slot, FhLogger log)
    {
        EnterLoadMode.fnptr!();
        if (!FhApi.Saves.impl_execute(slot))
        {
            LeaveLoadMode();
            log.Warning($"[game-harness] Fahrenheit couldn't load save slot {slot}: it's missing or fails FFX's CRC check");
            return false;
        }

        CopyIntoSaveData.fnptr!(Globals.save_data, FhUtil.ptr_at<byte>(SaveBufferRva));
        ApplyScreenMode.fnptr!();
        ApplyVibration.fnptr!();
        Fahrenheit.FFX.FhCall.AtelSetEventJump2.fnptr!(SavedRoom, 0, 1);
        return true;
    }

    // Bot: A failed CRC check leaves load mode itself; a missing file leaves it open, with the input lock held.
    private static void LeaveLoadMode()
    {
        if (FhApi.Saves.impl_get_system_mode(out FhSaveSystemMode? mode) && mode == FhSaveSystemMode.LOAD) FhApi.Saves.impl_abort();
    }
}
