using System;
using System.IO;
using System.Linq;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 what is true of the game being played after each of FFX's updates, from the first with a room, its lights and
// the tables in: UE5 begins play with it, and from then on takes all of FFX's state to be there.
[FhLoad(FhGameId.FFX)]
public sealed class SessionModule : FhModule
{
    private const string SaveFolderPrefix = "ffx_";

    private readonly StateSender<SessionRecord> _channel = Ue5Channels.SendState<SessionRecord>("ffx.session");
    private readonly SessionSource _session = new();
    private bool _started;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        FhApi.Events.Common.GameLoop.PostLoadGame.subscribe(loaded => _session.MarkLoaded(loaded.save_slot_idx));
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        SessionRecord session = _session.Read();
        _started = _started || (RoomArrival.IsIn && FfxTables.AreLoaded && FfxLevelRig.Read() is not null);
        if (_started) _channel.Set(session);
    }

    // Bot: Fahrenheit calls this with each save FFX writes, the auto save's included; only the file's path says which.
    public override void save_local_state(FileStream local_state_file)
    {
        string? folder = local_state_file.Name.Split(Path.DirectorySeparatorChar).LastOrDefault(part => part.StartsWith(SaveFolderPrefix, StringComparison.Ordinal));
        if (folder is null || !int.TryParse(folder.AsSpan(SaveFolderPrefix.Length), out int slot))
        {
            _logger.Error($"[session] a game was saved, but {local_state_file.Name} names no save slot");
            return;
        }
        _session.MarkSaved(slot);
    }
}
