using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 the room FFX is in, its exits, and the room it is on its way to, after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class RoomModule : FhModule
{
    private readonly StateSender<RoomRecord>     _roomChannel  = Ue5Channels.SendState<RoomRecord>("ffx.room");
    private readonly StateSender<ExitsRecord>    _exitsChannel = Ue5Channels.SendState<ExitsRecord>("ffx.room.exits");
    private readonly StateSender<NextRoomRecord> _nextChannel  = Ue5Channels.SendState<NextRoomRecord>("ffx.room.next");

    private readonly ExitSource _exits = new();
    private RoomSource? _room;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _room = new RoomSource(new PlaceName(_logger));
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        if (_room!.Read() is RoomRecord room) _roomChannel.Set(room);
        if (_exits.Read() is ExitsRecord exits) _exitsChannel.Set(exits);
        _nextChannel.Set(NextRoom.Read());
    }
}
