# Harness Viewer
The user's read-only live view of the harness: lease, room map, and the lease holder's harness calls. Any number of
viewers can watch the same FFX and daemon; none needs the lease.

```powershell
python .\ffx-game-harness\Viewer\harness_viewer.py [--tailscale] [--port N]   # builds web/ with npm, then serves
```

- The user's viewer runs from the game folder on port 8765 (and Tailscale). Agents never stop or restart it
- Run from a worktree, a viewer takes a free port and prints its URL; work on the viewer there
- Hot reload: `$env:VIEWER_PORT = <that port>; npm run dev` in `web/`
- Whether the page looks right is the user's call: give them the URL and ask

## Layout
- `harness_viewer.py` serves `/state`, captures and recordings from `run/captures` under `/captures/` (in byte ranges,
  for video seeking), and the built page from `web/dist`
- `ffx_sections.py` reads the mod's harness sections; it mirrors `fahrenheit/mods/ffx-ue5/src/GameHarness/GameHarnessLayout.cs`,
  and the viewer refuses to start when that file's layout versions differ from it
- `harness_daemon.py` polls the daemon's `status` over its pipe, never taking the lease
- `call_journal.py` tails the daemon's call journal, `run/calls.jsonl` (`Daemon/CallJournal.cs` writes it), and follows
  the lease holder, or the last one, by its client name
- `claude_sessions.py` names the holder's Claude Code session from `~/.claude/sessions/<pid>.json` while it runs
- `web/` is React, TypeScript, Tailwind and daisyUI; `web/src/state.ts` types the `/state` payload

## Testing a harness change
The daemon is the game folder's build. To try this checkout's without merging, build it here, have the user run
`ffx-game-harness stop-daemon`, and run this checkout's `bin\Release\net10.0-windows\ffx-game-harness.exe daemon`: it
finds the game folder's `run/` and takes the same pipe. Each MCP server's first call after a swap fails ("lost the
harness daemon") and the next reconnects. Afterwards `stop-daemon` again; the next client call starts the game folder's.

## npm
The game folder's path has a `&`, which breaks npm's `.bin` shims (cmd.exe splits on it). Scripts in
`web/package.json` call `node node_modules/<package>/<entry>` instead; keep new ones that way.
