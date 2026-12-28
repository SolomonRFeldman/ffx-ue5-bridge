using System.Collections.Generic;

namespace FfxUe5;

// Bot: Follows FFX's message windows: a line for each page it shows, and the choices in them.
internal sealed unsafe class DialogueSource
{
    private readonly record struct ShownPage(nint Address, LineRecord Line);

    private readonly ShownPage[] _shown = new ShownPage[MessageWindows.Count];
    private int          _lineCount;
    private int          _choiceCount;
    private ChoiceRecord _choice = ChoiceRecord.None;
    private ChoiceRecord _made   = ChoiceRecord.None;

    public DialogueRecord Read()
    {
        FollowChoice();
        return new DialogueRecord(ReadLines(), _choice, _made);
    }

    private LineRecord[] ReadLines()
    {
        var lines = new List<LineRecord>();
        for (int window = 0; window < MessageWindows.Count; window++)
        {
            byte* page = MessageWindows.PageOf(window);
            if ((nint)page != _shown[window].Address) _shown[window] = new ShownPage((nint)page, page == null ? default : ReadLine(window, page));
            if (_shown[window].Line.Number != 0) lines.Add(_shown[window].Line);
        }
        return lines.ToArray();
    }

    // Bot: Numbered 0 for a page with no words, such as the title menu's.
    private LineRecord ReadLine(int window, byte* page)
    {
        string text = MessagePage.Read(window, page).Text;
        return text.Length == 0 ? default : new LineRecord(++_lineCount, window, text);
    }

    private void FollowChoice()
    {
        if (_choice.Number != 0 && MessageWindows.HasChosen(_choice.Window))
            _made = _choice with { Cursor = MessageWindows.CursorOf(_choice.Window) };

        if (MessageWindows.ReadChoice() is not MessageChoice choice || choice.IsNumberEntry || TitleMenuList.Matches(choice))
        {
            _choice = ChoiceRecord.None;
            return;
        }

        bool sameChoice = _choice.Number != 0 && _choice.Window == choice.Window;
        _choice = new ChoiceRecord(sameChoice ? _choice.Number : ++_choiceCount, choice.Window, choice.Options, choice.Cursor);
    }
}
