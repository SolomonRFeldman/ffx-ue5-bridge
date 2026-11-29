using System;
using System.Diagnostics;
using System.Globalization;
using System.IO;

namespace FfxGameHarness;

// Bot: Keeps harness state edits and scenario loads out of the user's auto saves. FFX rewrites ffx_000 on entering a
// room, so the first edit or load copies every save set's ffx_000 aside, naming the harness FFX it guards, and puts
// them back the moment that FFX exits, however it ends. The copies and the guarded FFX live on disk, so a restarted
// daemon watches the same FFX again. A guard that can't tell whether another FFX touched the auto saves since (its
// FFX ended while no daemon watched, or another FFX runs) restores nothing: it keeps the copies aside and says where.
internal sealed class AutoSaveGuard(HarnessPaths paths, HarnessOwnership ownership, DaemonLog log)
{
    private const string AutoSaveName = "ffx_000";

    private readonly object _lock = new();
    private Process? _watched;

    private string SavesDir  => Path.Combine(paths.GameDir, "fahrenheit", "saves");
    private string GuardDir  => Path.Combine(paths.RunDir, "autosave-guard");
    private string Protected => Path.Combine(GuardDir, "protected");
    private string Copies    => Path.Combine(GuardDir, "saves");

    public void Protect()
    {
        lock (_lock)
        {
            Process game = HarnessFfx();
            if (GuardedGame() is { } guarded)
            {
                if (guarded == GameIdentity.Of(game))
                {
                    game.Dispose();
                    return;
                }
                KeepCopiesAside($"its guarded FFX pid {guarded.Pid} ended without a restore");
            }
            if (Directory.Exists(GuardDir)) Directory.Delete(GuardDir, recursive: true);

            foreach (string autoSave in AutoSaves())
            {
                string copy = Path.Combine(Copies, Path.GetRelativePath(SavesDir, autoSave));
                Directory.CreateDirectory(Path.GetDirectoryName(copy)!);
                File.Copy(autoSave, copy);
            }
            File.WriteAllText(Protected, GameIdentity.Of(game).ToString());
            Watch(game);
            log.Info($"auto saves copied aside while FFX pid {game.Id} runs");
        }
    }

    // Bot: At daemon start: watch the guarded FFX again, or settle a guard whose FFX ended unwatched.
    public void Resume()
    {
        lock (_lock)
        {
            if (GuardedGame() is not { } guarded) return;
            if (guarded.Running() is { } game) Watch(game);
            else KeepCopiesAside($"FFX pid {guarded.Pid} ended while no harness daemon watched it");
        }
    }

    // Bot: Puts the copies back once the guarded FFX is gone and no other FFX could write the auto saves afterwards.
    public void Restore()
    {
        lock (_lock)
        {
            if (GuardedGame() is not { } guarded || guarded.Running() != null) return;
            if (Process.GetProcessesByName("FFX").Length > 0)
            {
                KeepCopiesAside($"another FFX was running when the guarded FFX pid {guarded.Pid} ended");
                return;
            }

            foreach (string autoSave in AutoSaves())
            {
                if (!File.Exists(Path.Combine(Copies, Path.GetRelativePath(SavesDir, autoSave)))) File.Delete(autoSave);
            }
            if (Directory.Exists(Copies))
            {
                foreach (string copy in Directory.EnumerateFiles(Copies, AutoSaveName, SearchOption.AllDirectories))
                    File.Copy(copy, Path.Combine(SavesDir, Path.GetRelativePath(Copies, copy)), overwrite: true);
            }
            Directory.Delete(GuardDir, recursive: true);
            log.Info("auto saves restored");
        }
    }

    private Process HarnessFfx()
    {
        int pid = ownership.Owned("FFX")?.Pid ?? throw new HarnessException("the auto saves are guarded only while the harness's FFX runs; call start_ffx first");
        return Process.GetProcessById(pid);
    }

    private void Watch(Process game)
    {
        _watched?.Dispose();
        _watched = game;
        game.EnableRaisingEvents = true;
        game.Exited += (_, _) => RestoreLogged();
        if (game.HasExited) Restore();
    }

    // Bot: Exited runs on a pool thread, where an exception would end the daemon. A restore that fails here is never
    // retried later, when the user may have played in between: the copies are kept aside.
    private void RestoreLogged()
    {
        try
        {
            Restore();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            try
            {
                KeepCopiesAside($"restoring them failed after the guarded FFX exited ({ex.Message})");
            }
            catch (Exception keep) when (keep is IOException or UnauthorizedAccessException)
            {
                log.Error($"auto saves not restored after the guarded FFX exited ({ex.Message}), and the guard couldn't be set aside ({keep.Message}); the copies are in {GuardDir}");
            }
        }
    }

    private void KeepCopiesAside(string why)
    {
        string kept = Path.Combine(paths.RunDir, $"autosave-guard-kept-{DateTime.UtcNow:yyyyMMdd-HHmmss}");
        Directory.Move(GuardDir, kept);
        File.Delete(Path.Combine(kept, "protected"));
        log.Error($"auto saves not restored: {why}, so the current ones may hold newer play. The copies from before the harness's edits are in {kept}");
    }

    // Bot: A guard that names no FFX (unreadable) reads as one whose FFX is gone.
    private GameIdentity? GuardedGame() => File.Exists(Protected) ? GameIdentity.Parse(File.ReadAllText(Protected)) ?? default : null;

    private string[] AutoSaves() => Directory.Exists(SavesDir)
        ? Directory.GetFiles(SavesDir, AutoSaveName, SearchOption.AllDirectories)
        : [];

    // Bot: A process by pid and start time, so a reused pid isn't taken for the guarded FFX.
    private readonly record struct GameIdentity(int Pid, long StartTicks)
    {
        public static GameIdentity Of(Process game) => new(game.Id, game.StartTime.ToUniversalTime().Ticks);

        public static GameIdentity? Parse(string text)
        {
            string[] parts = text.Split(' ');
            return parts.Length == 2 && int.TryParse(parts[0], CultureInfo.InvariantCulture, out int pid)
                                     && long.TryParse(parts[1], CultureInfo.InvariantCulture, out long start)
                ? new GameIdentity(pid, start)
                : null;
        }

        public Process? Running()
        {
            if (Pid == 0) return null;
            try
            {
                Process game = Process.GetProcessById(Pid);
                if (!game.HasExited && Of(game) == this) return game;
                game.Dispose();
            }
            catch (ArgumentException) { }
            catch (InvalidOperationException) { }
            return null;
        }

        public override string ToString() => $"{Pid} {StartTicks}";
    }
}
