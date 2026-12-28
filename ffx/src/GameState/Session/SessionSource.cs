using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Follows the game being played, from its start through its saves, and reads what is true of it now.
internal sealed unsafe class SessionSource
{
    private GameStart _start;
    private bool _inPlay;
    private uint _loadCount;
    private uint _newGameCount;
    private uint _saveCount;
    private int  _lastSavedSlot = SessionRecord.NoSave;
    private int  _saveSlot      = SessionRecord.NoSave;

    // Bot: The save's data is in, but not yet its room.
    public void MarkLoaded(int slot)
    {
        _start    = GameStart.Load;
        _saveSlot = slot;
    }

    // Bot: FFX's auto save doesn't change which save the player is on.
    public void MarkSaved(int slot)
    {
        _saveCount++;
        _lastSavedSlot = slot;
        if (slot != SessionRecord.AutoSave) _saveSlot = slot;
    }

    public SessionRecord Read()
    {
        FollowStart();

        return new SessionRecord(
            _inPlay,
            FfxPauseScreen.IsOpen,
            _start,
            _loadCount,
            _newGameCount,
            _saveCount,
            _lastSavedSlot,
            _saveSlot,
            (int)Globals.save_data->time);
    }

    private void FollowStart()
    {
        bool wasInPlay = _inPlay;
        _inPlay = FfxPlayState.InPlay;
        if (_inPlay && !wasInPlay && _start == GameStart.None) _start = GameStart.NewGame;
        if (!_inPlay)
        {
            _start    = GameStart.None;
            _saveSlot = SessionRecord.NoSave;
        }
        if (_start == GameStart.None || !RoomArrival.IsIn) return;

        if (_start == GameStart.Load) _loadCount++;
        else                          _newGameCount++;
        _start = GameStart.None;
    }
}
