using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: Follows the interaction the player started, from FFX's asking a script for it to that script's being done.
internal sealed unsafe class Conversation
{
    // Bot: Of the script controller: a press of Cross or Square was taken this update, which kind it asks for, and of whom.
    private const int OffsetPressed = 0x1E4;
    private const int OffsetKind    = 0x1E6;
    private const int OffsetTarget  = 0x1E8;

    public int    With  { get; private set; } = InteractionRecord.None;
    public ushort Entry { get; private set; }
    public uint   Count { get; private set; }

    // Bot: The one whose script was done this update.
    public int JustLeft { get; private set; } = InteractionRecord.None;

    public void Follow(AtelWorkerController* controller)
    {
        JustLeft = InteractionRecord.None;
        if (With != InteractionRecord.None && !Runs(controller->worker(With), Entry))
        {
            JustLeft = With;
            With     = InteractionRecord.None;
        }
        if (With != InteractionRecord.None || ((byte*)controller)[OffsetPressed] == 0) return;

        short target = *(short*)((byte*)controller + OffsetTarget);
        if (target < 0) return;

        AtelBasicWorker* worker = controller->worker(target);
        ushort entry = TalkScript.EntryFor(worker, ((byte*)controller)[OffsetKind]);
        if (!Runs(worker, entry)) return;

        With  = target;
        Entry = entry;
        Count++;
    }

    public void Forget() => With = JustLeft = InteractionRecord.None;

    // Bot: A request waits in its worker's queue until its entry point returns.
    private static bool Runs(AtelBasicWorker* worker, ushort entry)
    {
        for (AtelSignal* signal = worker->pending_signal_queue; signal != null; signal = signal->ptr_next)
            if (signal->entry_point == entry && signal->state != AtelSignalState.ACKNOWLEDGED) return true;
        return false;
    }
}
