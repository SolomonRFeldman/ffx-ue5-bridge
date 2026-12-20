using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Holder is "queue" when the lease is free but agents who started waiting first go before you.
internal sealed record AcquireReply(bool Granted, string Holder, string? Reason, string? Checkout, int Waiting);

// Bot: Who holds the harness: the lease, the line waiting for it, and handing it to the user and back.
internal sealed class LeaseMethods(HarnessLease lease, HarnessQueue queue, HarnessOwnership ownership, HarnessStatus status, DaemonLog log) : IMethodGroup
{
    private const string CheckoutDescription = "Absolute path of the checkout you build in: the main checkout, or your git worktree of it";

    private static readonly TimeSpan LeasePoll = TimeSpan.FromMilliseconds(500);

    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("harness_status", MethodAccess.Open,
            "Who holds the harness (the user, an agent's lease, or nobody), the agents waiting for it in turn order, which FFX/fhstage0/UnrealEditor processes run, whose they are and, for the harness's, the checkout and content hash of the build they run, FFX's state if it is ticking, ffx_held_at_boot (a fresh FFX waiting at its first frame for UE5 to play or a call that needs it running), and ue5_frames: the UE5 play session's frames, shaped as snapshot's frames (null with no play session, {error} when the plugin and harness builds disagree).",
            [], async c => await status.ReportAsync(c.Ct)) { ReadOnly = true },

        new("acquire_harness", MethodAccess.Open,
            "Take the harness lease before driving FFX (input, warp, start/stop, scenarios), for the checkout you build in: start_ffx and start_ue5 run its builds. Returns granted=false with the holder when the user or another agent has it, or when agents already wait for it (they go first); then work without the harness or call wait_for_harness. The lease ends on release_harness or when this session ends; after 10 minutes with no harness calls from you, the first agent waiting takes it over, and after 30 it ends by itself; minutes in which someone plays the harness's UE5 (it gets their input) count as calls. Ending it stops the FFX and editor the harness started.",
            [Param.Required("reason", ParamType.String, "What you are testing, shown to others who find the harness busy"),
             Param.Required("checkout", ParamType.String, CheckoutDescription)],
            c => Task.FromResult<object?>(Acquire(c.Client, c.Str("reason"), Checkout.At(c.Str("checkout"))))),

        new("wait_for_harness", MethodAccess.Open,
            "Join the line for the harness and block until your turn, then take the lease. Agents get it in the order they started waiting; the user outranks the line. A wait that times out keeps your place for 2 minutes, so call it again straight away to stay in line: a lease freed while you aren't waiting goes to the next agent who is. In the main conversation a call still waiting after two minutes moves to the background, so you can keep working meanwhile.",
            [Param.Required("reason", ParamType.String, "What you are testing, shown to others who find the harness busy"),
             Param.Required("checkout", ParamType.String, CheckoutDescription),
             Param.Defaulted("timeout_seconds", ParamType.Integer, 600, "Give up after this many seconds")],
            async c => await WaitAsync(c)) { Interruptible = true },

        new("release_harness", MethodAccess.Open,
            "Give the lease back when you are done with live runs. This stops the FFX and editor the harness started.",
            [], c => Task.FromResult<object?>(new { Released = lease.Release(c.Client) })),

        new("hand_to_user", MethodAccess.Drive,
            "Hand the harness to the user to look at something, with the question you want them to answer: it becomes the user's claim, shown by ffx-game-harness status, so no agent drives and the harness stops nothing until you call resume_harness or they run ffx-game-harness return. Your lease stays; 30 minutes with no harness calls from you ends the hand-off and the lease, stopping the FFX and editor the harness started. Needs the lease.",
            [Param.Required("question", ParamType.String, "The specific question for the user, e.g. whether Tidus's hair moves with his head")],
            async c => await HandToUserAsync(c)),

        new("resume_harness", MethodAccess.Open,
            "Take the harness back from the user once their answer to your hand_to_user question gives you what you need. Only ends a hand-off you made; a claim the user made themselves stays theirs.",
            [], async c => await ResumeAsync(c)),
    ];

    private AcquireReply Acquire(string client, string reason, Checkout checkout)
    {
        int waiting = queue.Line.Count(q => q.Waiting && q.Client != client);
        UserHold user = ownership.Evaluate();
        if (user.Holds) return new AcquireReply(false, "user", user.Reason, null, waiting);
        if (lease.Current is var current && current?.Client != client && !queue.IsNext(client))
            return current != null
                ? new AcquireReply(false, current.Client, current.Reason, current.Checkout.Root, waiting)
                : new AcquireReply(false, "queue", "agents who started waiting before you go first", null, waiting);

        bool granted = lease.TryAcquire(client, reason, checkout, out LeaseHolder holder);
        if (granted)
        {
            queue.Remove(client);
            log.Info($"lease to {client} for {checkout.Root}: {reason}");
        }
        return new AcquireReply(granted, holder.Client, holder.Reason, holder.Checkout.Root, waiting);
    }

    private async Task<AcquireReply> WaitAsync(MethodCall c)
    {
        Checkout checkout = Checkout.At(c.Str("checkout"));
        int timeoutSeconds = c.Int("timeout_seconds");
        var clock = Stopwatch.StartNew();
        using HarnessQueue.Place place = queue.Join(c.Client, c.Str("reason"), checkout);
        while (true)
        {
            AcquireReply reply = Acquire(c.Client, c.Str("reason"), checkout);
            if (reply.Granted) return reply;
            if (clock.Elapsed.TotalSeconds > timeoutSeconds)
            {
                string busy = reply.Holder == "queue" ? "the harness is passing to an agent ahead of you" : $"{reply.Holder} has the harness ({reply.Reason})";
                throw new HarnessException($"your turn didn't come within {timeoutSeconds}s: {busy} and you are #{queue.PositionOf(c.Client)} in line. Call wait_for_harness again straight away to keep your place; it's held for 2 minutes, though a lease freed while you aren't waiting goes to the next agent who is");
            }
            await Task.Delay(LeasePoll, c.Ct);
        }
    }

    private async Task<object> HandToUserAsync(MethodCall c)
    {
        string question = c.Str("question");
        ownership.Claim($"{c.Client} handed the harness over, asking: {question}", c.Client);
        log.Info($"{c.Client} handed the harness to the user: {question}");
        return await status.ReportAsync(c.Ct);
    }

    private async Task<object> ResumeAsync(MethodCall c)
    {
        ownership.TakeBack(c.Client);
        lease.RestartIdle();
        log.Info($"{c.Client} took the harness back");
        return await status.ReportAsync(c.Ct);
    }
}
