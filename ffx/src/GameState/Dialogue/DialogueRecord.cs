namespace FfxUe5;

// Bot: The channel ffx.dialogue: the lines FFX shows, the choice the player is making and the last one they made. Numbers count
// up from 1, so the same words shown again are another line; a choice numbered 0 is none.
internal readonly record struct DialogueRecord(LineRecord[] Lines, ChoiceRecord Choice, ChoiceRecord Made);

// Bot: One page of a message, in the message window FFX shows it in.
internal readonly record struct LineRecord(int Number, int Window, string Text);

// Bot: The option the cursor is on, 0-based, or was as the player chose.
internal readonly record struct ChoiceRecord(int Number, int Window, string[] Options, int Cursor)
{
    public static ChoiceRecord None { get; } = new(0, 0, [], 0);
}

// Bot: The channel ffx.dialogue.voice: the recording FFX plays, or played last. Id and Name are FFX's own; Number counts up
// from 1 with each.
internal readonly record struct VoiceRecord(int Number, bool Playing, int Id, string Name);
