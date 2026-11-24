using System;
using System.Collections.Generic;
using System.IO;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading;

namespace FfxGameHarness;

internal sealed record JournalStart(string Id, DateTime Time, string Client, string? Checkout, string Method, JsonObject? Params)
{
    public string Event => "start";
}

internal sealed record JournalEnd(string Id, DateTime Time, string Client, string Method, bool Ok, JsonNode? Result, string? Error, long Ms)
{
    public string Event => "end";
}

// Bot: Every client's calls and their replies, one JSON line as each starts and one as it ends, in run/calls.jsonl. Polls
// (hello, cancel, catalog, status, harness_status) aren't
// recorded. Past MaxBytes the file moves to calls.1.jsonl, replacing the one before.
internal sealed class CallJournal(HarnessPaths paths, DaemonLog log)
{
    private const long MaxBytes = 16 * 1024 * 1024;

    private static readonly HashSet<string> Polls = ["hello", "cancel", "catalog", "status", "harness_status"];

    private readonly object _lock = new();
    private long _calls;
    private bool _rotationBlocked;

    public bool Records(string method) => !Polls.Contains(method);

    public string Start(string client, string? checkout, HarnessRequest request)
    {
        string id = $"{Environment.ProcessId}-{Interlocked.Increment(ref _calls)}";
        Append(new JournalStart(id, DateTime.UtcNow, client, checkout, request.Method, request.Params));
        return id;
    }

    public void End(string id, string client, string method, HarnessReply reply, TimeSpan took)
        => Append(new JournalEnd(id, DateTime.UtcNow, client, method, reply.Ok, reply.Result, reply.Error, (long)took.TotalMilliseconds));

    private void Append(object line)
    {
        string json = JsonSerializer.Serialize(line, line.GetType(), HarnessProtocol.Json);
        lock (_lock)
        {
            RotateWhenFull();
            try
            {
                File.AppendAllText(paths.CallJournal, json + Environment.NewLine);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                ReportFailure($"writing {paths.CallJournal} failed: {ex.Message}");
            }
        }
    }

    // Bot: A reader holding the journal open blocks the move; the line still goes to the oversized file, and the failure is
    // reported once until a move succeeds.
    private void RotateWhenFull()
    {
        var journal = new FileInfo(paths.CallJournal);
        if (!journal.Exists || journal.Length <= MaxBytes) return;
        try
        {
            File.Move(journal.FullName, paths.PreviousCallJournal, overwrite: true);
            _rotationBlocked = false;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            if (!_rotationBlocked) ReportFailure($"rotating {paths.CallJournal} failed, it keeps growing until it can: {ex.Message}");
            _rotationBlocked = true;
        }
    }

    // Bot: Whatever broke the journal (a full disk, a missing run/) usually breaks daemon.log too; neither may fail the call.
    private void ReportFailure(string message)
    {
        try
        {
            log.Error(message);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { }
    }
}
