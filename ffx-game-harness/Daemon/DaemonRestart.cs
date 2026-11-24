using System.Threading;

namespace FfxGameHarness;

// Bot: A restart onto a new harness build, without dropping anyone. Once one is asked for, new calls are turned away
// for their clients to send again, interruptible calls are cancelled the same way, and the rest finish first.
internal sealed class DaemonRestart
{
    private readonly object                  _lock      = new();
    private readonly CancellationTokenSource _interrupt = new();
    private int     _running;
    private string? _reason;

    public bool Pending
    {
        get { lock (_lock) return _reason != null; }
    }

    public bool Idle
    {
        get { lock (_lock) return _running == 0; }
    }

    public CancellationToken InterruptToken => _interrupt.Token;

    // Bot: False once a restart is pending; the caller replies Restarting.
    public bool TryEnter()
    {
        lock (_lock)
        {
            if (_reason != null) return false;
            _running++;
            return true;
        }
    }

    public void Exit()
    {
        lock (_lock) _running--;
    }

    // Bot: False when one was already pending.
    public bool Request(string reason)
    {
        lock (_lock)
        {
            if (_reason != null) return false;
            _reason = reason;
        }
        _interrupt.Cancel();
        return true;
    }
}
