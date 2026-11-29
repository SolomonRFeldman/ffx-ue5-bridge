using System.IO;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: A room's script save variables, as the mod reads them from the room's event scripts: what they compare each
// with and store in it. The mod writes them into its deployed folder; story_progress is labelled.
internal sealed class RoomStateReader(FfxCommands ffx, HarnessPaths paths)
{
    private string StateFile => Path.Combine(paths.GameDir, "fahrenheit", "mods", "ffx-ue5", GameHarnessLayout.RoomStateFile);

    public async Task<JsonNode> ReadAsync(string? level, CancellationToken ct)
    {
        string room = RoomOf(level ?? (await ffx.CurrentAsync(ct)).Level);
        if (File.Exists(StateFile)) File.Delete(StateFile);

        await ffx.WriteRoomStateAsync(GameHarnessLayout.PackRoomName(room), ct);
        if (!File.Exists(StateFile)) throw new HarnessException($"FFX accepted room_state for {room} but wrote no {StateFile}; is the harness's FFX running this checkout's mod?");

        JsonNode state = JsonNode.Parse(File.ReadAllText(StateFile)) ?? throw new HarnessException($"{StateFile} is empty");
        foreach (JsonNode? variable in state["variables"]!.AsArray())
        {
            if (variable?["offset"]?.GetValue<string>() == $"0x{ScriptVariableWrite.StoryProgressOffset:X}") variable["name"] = "story_progress";
        }
        return state;
    }

    // Bot: map/bsil/bsil05 or bsil05 -> bsil05, the folder FFX's event files are keyed by.
    private static string RoomOf(string level)
    {
        string room = level.Trim().Trim('/');
        return room[(room.LastIndexOf('/') + 1)..].ToLowerInvariant();
    }
}
