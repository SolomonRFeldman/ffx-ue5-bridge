using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Puts FFX into a state without playing there: script save variables (story progress and the flags rooms
// check), queued battles and FFX's battle debug. Each copies the auto saves aside first, as each can change the save
// data (a battle's rewards included).
internal sealed class StateSetup(FfxCommands ffx, AutoSaveGuard autoSave)
{
    // Bot: Ticks from queueing a battle to its first command menu: the field's transition, the battle load, the intro
    // camera and any enemy turns that come first.
    private const uint BattleStartTicks = 1200;

    public async Task<FfxSnapshot> SetStateAsync(int? storyProgress, IReadOnlyList<string> variables, CancellationToken ct)
    {
        List<ScriptVariableWrite> writes = variables.Select(ScriptVariableWrite.Parse).ToList();
        if (storyProgress is int story) writes.Insert(0, ScriptVariableWrite.StoryProgress(story));
        if (writes.Count == 0) throw new HarnessException("set_state needs story_progress or variables");

        autoSave.Protect();
        FfxSnapshot now = ffx.LastSnapshot();
        foreach (ScriptVariableWrite write in writes) now = await ffx.SetScriptVariableAsync(write, ct);
        return now;
    }

    public async Task<FfxSnapshot> StartBattleAsync(string encounter, uint transition, CancellationToken ct)
    {
        uint id = FfxIdNames.Encounter(encounter);
        autoSave.Protect();
        await ffx.QueueBattleAsync(id, transition, ct);
        return await ffx.WaitUntilAsync(s => s.InBattle && BattleCommandMenu.IsOpen(s), BattleStartTicks,
                                        $"battle {encounter} ({id:X8}) to reach its first command menu", ct);
    }

    public async Task<FfxSnapshot> SetBattleDebugAsync(string flag, bool on, CancellationToken ct)
    {
        int id = FfxIdNames.BattleDebugFlag(flag);
        autoSave.Protect();
        return await ffx.SetBattleDebugAsync(id, on, ct);
    }
}
