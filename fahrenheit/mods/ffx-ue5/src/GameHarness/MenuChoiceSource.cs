using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: A menu waiting on the player: the cursor among its options' labels, 0-based. Window says which menu.</summary>
internal readonly record struct MenuChoice(byte Window, byte Cursor, string[] Options);

// Bot: Reads whichever of FFX's separate menu systems is waiting on the player, the one drawn on top first.
internal sealed class MenuChoiceSource
{
    private readonly FhSaveScreenChoiceSource _fhSaveScreen = new();
    private readonly SaveScreenChoiceSource   _saveScreen   = new();

    public void Install(FhModule owner, FhLogger logger)
    {
        _fhSaveScreen.Install(logger);
        _saveScreen.Install(owner, logger);
    }

    public MenuChoice? Read()
        => _fhSaveScreen.Read()
        ?? _saveScreen.Read()
        ?? MessageChoiceSource.Read()
        ?? TkWindowChoiceSource.Read()
        ?? PauseMenuChoiceSource.Read()
        ?? BattleCommandChoiceSource.Read()
        ?? PartyChangeChoiceSource.Read();
}
