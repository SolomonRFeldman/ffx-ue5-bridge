using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading.Tasks;

namespace FfxGameHarness;

internal sealed record AcquireReply(bool Granted, string Holder, string? Reason, string? Checkout);

// Bot: Who holds the harness: the lease, waiting for it, and handing it to the user and back.
internal sealed class LeaseMethods(HarnessLease lease, HarnessOwnership ownership, HarnessStatus status, DaemonLog log) : IMethodGroup
{
    private const string CheckoutDescription = "Absolute path of the checkout you build in: the game folder, or your git worktree of it";

    private static readonly TimeSpan LeasePoll = TimeSpan.FromMilliseconds(500);

    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("harness_status", MethodAccess.Open,
            "Who holds the harness (the user, an agent's lease, or nobody), which FFX/fhstage0/UnrealEditor processes run, whose they are and, for the harness's, the checkout and content hash of the build they run, FFX's state if it is ticking, and ue5_frames: the UE5 play session's frames, shaped as snapshot's frames (null with no play session, {error} when the plugin and harness builds disagree).",
            [], async c => await status.ReportAsync(c.Ct)) { ReadOnly = true },

        new("acquire_harness", MethodAccess.Open,
            "Take the harness lease before driving FFX (input, warp, start/stop, scenarios), for the checkout you build in: start_ffx and start_ue5 run its builds. Returns granted=false with the holder when the user or another agent has it; then work without the harness or call wait_for_harness. The lease ends on release_harness or when this session ends; after 10 minutes with no harness calls from you, another agent's acquire takes it over, and after 30 it ends by itself. Ending it stops the FFX and editor the harness started.",
            [Param.Required("reason", ParamType.String, "What you are testing, shown to others who find the harness busy"),
             Param.Required("checkout", ParamType.String, CheckoutDescription)],
            c => Task.FromResult<object?>(Acquire(c.Client, c.Str("reason"), Checkout.At(c.Str("checkout"))))),

        new("wait_for_harness", MethodAccess.Open,
            "Block until the harness is free, then take the lease. In the main conversation a call still waiting after two minutes moves to the background, so you can keep working meanwhile.",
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
        UserHold user = ownership.Evaluate();
        if (user.Holds) return new AcquireReply(false, "user", user.Reason, null);

        bool granted = lease.TryAcquire(client, reason, checkout, out LeaseHolder holder);
        if (granted) log.Info($"lease to {client} for {checkout.Root}: {reason}");
        return new AcquireReply(granted, holder.Client, holder.Reason, holder.Checkout.Root);
    }

    private async Task<AcquireReply> WaitAsync(MethodCall c)
    {
        Checkout checkout = Checkout.At(c.Str("checkout"));
        int timeoutSeconds = c.Int("timeout_seconds");
        var clock = Stopwatch.StartNew();
        while (true)
        {
            AcquireReply reply = Acquire(c.Client, c.Str("reason"), checkout);
            if (reply.Granted) return reply;
            if (clock.Elapsed.TotalSeconds > timeoutSeconds)
                throw new HarnessException($"the harness didn't free up within {timeoutSeconds}s; {reply.Holder} has it ({reply.Reason})");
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
