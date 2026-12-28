using Fahrenheit.FFX;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads the room FFX is in, keeping the one it leaves until the next is in.
internal sealed unsafe class RoomSource(PlaceName place)
{
    private RoomRecord? _room;

    // Bot: Null until FFX's first room is in.
    public RoomRecord? Read()
    {
        if (!RoomArrival.IsIn) return _room;

        SaveData* save = Globals.save_data;
        return _room = new RoomRecord(
            save->current_room_id,
            LevelNames.Of(save->now_eventjump_map_no),
            place.Read(),
            save->last_room_id,
            save->current_spawnpoint,
            save->is_map_underwater != 0);
    }
}
