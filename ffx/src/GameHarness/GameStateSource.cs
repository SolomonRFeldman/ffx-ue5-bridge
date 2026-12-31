using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads the game state the game harness reports to ffx-game-harness.
internal static unsafe class GameStateSource
{
    // Bot: DAT_00c421d8, the encounter booster FUN_00657140 cycles.
    private const nint OffsetEncounterRate = 0x8421D8;

    public static GameHarnessSnapshot Read(PadScript pad, SteerState steer, MenuChoice? choice, FrameRate frames)
    {
        Fahrenheit.FFX.SaveData* save = Globals.save_data;

        return new GameHarnessSnapshot(
            LevelNames.ReadLoaded(),
            save->current_room_id,
            save->now_eventjump_map_no,
            save->story_progress,
            *Globals.event_id,
            FfxBattle.IsOn,
            pad.TicksLeft,
            pad.ScriptedPolls,
            choice,
            PlayerPoseSource.Read(),
            PlayerPoseSource.ReadStickAxes().ForwardYaw,
            Globals.Battle.btl->battle_state,
            steer,
            (byte)FhUtil.get_at<int>(OffsetEncounterRate),
            BattlePlaceSource.Read(),
            TargetPickSource.Read(),
            ResultsScreenSource.Read(),
            frames);
    }
}
