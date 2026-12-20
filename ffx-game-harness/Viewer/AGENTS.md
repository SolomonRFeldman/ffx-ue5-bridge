# Harness Viewer
The user's live view of the harness: lease, room map or battle, and the harness calls of the lease holder or of any
agent the user picks. Any number of viewers can watch the same FFX and daemon; none needs the lease. Its toolbar is the
user's own harness client, "user viewer", which waits for the lease like any agent and starts and stops FFX and UE5 on
the checkout the user picks, and captures their windows, lease or not.

```powershell
python .\ffx-game-harness\Viewer\harness_viewer.py [--tailscale] [--port N]   # builds web/ with npm, then serves
```

- The user's viewer runs from the main checkout on port 8765 (and Tailscale). Agents never stop or restart it
- Run from a worktree, a viewer takes a free port and prints its URL; work on the viewer there. It has no toolbar unless
  `$env:FFX_GAME_HARNESS_INSTANCE` names a test daemon, so it never drives the real harness as the user
- Hot reload: `$env:VIEWER_PORT = <that port>; npm run dev` in `web/`
- Whether the page looks right is the user's call: give them the URL and ask

## Layout
- `harness_viewer.py` serves `/state`, captures and recordings from `run/captures` under `/captures/` (in byte ranges,
  for video seeking), and the built page from `web/dist`
- `harness_daemon.py` polls the daemon's `status` over its pipe and asks its `watch` (`Daemon/ViewerFeed.cs`) for the game
  when a page polls, never taking the lease. The mod's shared memory is the daemon's to read, not the viewer's
- `call_journal.py` tails the daemon's call journal, `run/calls.jsonl` (`Daemon/CallJournal.cs` writes it), keeping
  the recent calls of the last 20 clients; `/state?agent=<client>` shows one, otherwise the lease holder (or the last one)
- `harness_user.py` is the user's client: a standing connection that keeps its lease while the viewer runs, and a
  pipe per call, which the page starts with `POST /user/call` and cancels with `POST /user/cancel`, and a capture
  beside them with `POST /user/capture`, its latest reply in `/state`'s `user` (all need the
  `X-Harness-Viewer` header and the viewer's own address as Host, so no other site's page can drive the harness; calls
  are limited to the toolbar's methods and the main checkout and its worktrees). It starts the daemon when none answers
- `checkouts.py` lists the main checkout, its worktrees and the UE5 project's mods for `/checkouts`
- `claude_sessions.py` names each agent's Claude Code session from `~/.claude/sessions/<pid>.json` while it runs
- `web/` is React, TypeScript, Tailwind and daisyUI; `web/src/state.ts` types the `/state` payload. The page is designed
  for a phone first, one view at a time behind a tab bar: unprefixed classes are the phone's, with touch-sized controls,
  and `lg:` ones lay the views side by side

## Testing a harness change
The daemon agents use is the main checkout's build. To try this checkout's beside it, build it here with
`ffx-game-harness\build.ps1` and set `$env:FFX_GAME_HARNESS_INSTANCE` to the worktree's name for its commands and for
a viewer run from here: the daemon it starts has its own pipe and run folder (`ffx-game-harness/run-<name>`). AGENTS.md at the repo
root (Build ffx-game-harness) has the rest.

## npm
A checkout inside the game folder has a `&` in its path, which breaks npm's `.bin` shims (cmd.exe splits on it). Scripts in
`web/package.json` call `node node_modules/<package>/<entry>` instead; keep new ones that way.
