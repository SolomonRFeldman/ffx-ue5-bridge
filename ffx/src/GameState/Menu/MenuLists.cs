using Fahrenheit;

namespace FfxUe5;

// Bot: Reads whichever of FFX's separate menu systems is waiting on the player, the one drawn on top first. Message windows are
// the dialogue's, but for the title menu.
internal sealed class MenuLists
{
    private readonly FhSaveScreenList _fhSaveScreen = new();
    private readonly SaveScreenList   _saveScreen   = new();

    public bool IsSaveScreenOpen => _fhSaveScreen.IsOpen || _saveScreen.IsOpen;

    public void Install(FhModule owner, FhLogger logger)
    {
        _fhSaveScreen.Install(logger);
        _saveScreen.Install(owner, logger);
    }

    public MenuList? ReadSaveScreen() => _fhSaveScreen.Read() ?? _saveScreen.Read();

    public MenuList? ReadOthers()
        => TitleMenuList.Read()
        ?? PopupList.Read()
        ?? MainMenuList.Read()
        ?? BattleCommandList.Read()
        ?? PartyChangeList.Read();
}
