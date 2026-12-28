namespace FfxUe5;

// Bot: The channel ffx.session. Starting is the game that is loading or beginning until the room it opens in is in;
// LoadCount or NewGameCount goes up in the update that room is. SaveSlot is the one the game was last loaded from or saved
// to, NoSave when neither. Paused is FFX's own pause, not the one UE5 asks for.
internal readonly record struct SessionRecord(
    bool InPlay,
    bool Paused,
    GameStart Starting,
    uint LoadCount,
    uint NewGameCount,
    uint SaveCount,
    int  LastSavedSlot,
    int  SaveSlot,
    int  PlayTimeSeconds)
{
    public const int NoSave   = -1;
    public const int AutoSave = 0;
}

internal enum GameStart : byte { None, Load, NewGame }
