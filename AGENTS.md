# Project
This project's purpose is to use the native Final Fantasy 10 game to emit game state to an Unreal Engine 5 renderer.

This is comprised of two parts, a Fahrenheit mod called 'ffx-ue5-bridge' in `ffx/`, which intercepts and emits game events and state,
and a UE5 project in `ue5/`, whose FFXBridge modules handle communication on the UE5 side.

First milestone, which is in progress, is to send all asset locations in 3d and 2d space in game, and the file locations on disk,
to completely render the game in UE5. We will also drive the game's user input from UE5 and eventually shut down the display of the native game.

Then we will begin replacing assets one by one with ones that take advantage of UE5's capabilities.

# Guidance
Only change the ffx-ue5-bridge mod. It runs on a stock upstream Fahrenheit release, unmodified; changing Fahrenheit means an upstream PR,
which needs the user's explicit yes.

# Where things live
- A checkout can be anywhere. "The game folder" is the FINAL FANTASY X/X-2 HD Remaster
  install, the folder of `FFX.exe`
- "The Fahrenheit folder" is the gitignored `fahrenheit` in the main checkout, where Fahrenheit and the built mod run and where
  FFX's logs, saves and dumps are, so never `git clean -x` there. `fahrenheit-folder.ps1` names it, for the scripts and the
  harness alike
- `game-folder.ps1` finds the game folder, for the scripts and the harness alike: the Path to Game set in Fahrenheit's
  launcher, which UE5 plays too
- `ue5-tools/ue5-project.ps1` finds the engine the `.uproject` names, through the Epic Games Launcher or Unreal's own list of
  source builds
- The harness's runs live in the main checkout only
- UE5 mods: their sources are plugins in a checkout's `ue5/Mods`, which its editor loads and `ue5/Mods/loadorder` orders. Built
  by `ue5-tools/build_mod.ps1`, each is a Fahrenheit mod, which the packaged game loads from Fahrenheit's `mods` by its `loadorder`
- A UE5 mod's `Fahrenheit` folder is its half in FFX: a Fahrenheit mod project named after it, or plain files such as `efl`. For
  mods in `ue5/Mods/loadorder`, `ue5-tools/install-dev-mods.ps1` builds and installs it at each dev launch of FFX, the editor's
  included. `start_ffx` leaves an FFX that already runs the checkout's bridge running, so after changing only that half,
  `stop_ffx` first
- There is one Fahrenheit folder, so FFX runs the mod of whichever checkout launched it last

# The channel API
`ffx/src/Channels` (`Ue5Channels`) and `Channels` in `ue5/Source/FFXBridge` (`UFFXChannelSubsystem`) are the two halves of one
API, which mods use too. Its calls and what they do are the same in both games, both ways, so change both halves in the same
PR. The code behind them, and each language's way of listening, may differ. Blueprint's nodes are UE5's alone.

# Which starts which
- A player enables the mod in Fahrenheit's launcher and plays from there: the mod starts the packaged game in its folder
  (`ffx/src/GameLaunch`), which connects to the FFX already running. Closing either closes the other
- UE5 starts FFX when none runs: the editor as it opens, after putting its checkout's mod in place with `install-mod.ps1`, or
  the packaged game run directly (`GameLaunch` in FFXBridge)
- In UE5 nothing begins play until FFX is in a room (`AFFXBridgeGameMode`), so code that runs from `BeginPlay` on never checks
  whether FFX is there. Constructors, a subsystem's `Initialize` and `OnWorldBeginPlay` run before that
- The mod starts nothing when `FFX_UE5_NO_GAME_LAUNCH` (set by UE5 and `launch-ffx.ps1`) or the harness's
  `FFX_UE5_GAMEHARNESS` is set, or when its folder holds no packaged game, as on a source build
- Only `install-fahrenheit.ps1` and `ue5-tools/install-dev-mods.ps1` write Fahrenheit's load order, for a checkout's own
  Fahrenheit. A player's is theirs to change

# Build & Deployment Commands

## Build a release
```powershell
.\build-release.ps1
```
Builds everything a player downloads into `release/FFX-UE5-Bridge-<version>.zip`: the mod, the packaged game and INSTALL.md. The
version is the one in `ffx/ffx-ue5-bridge.csproj`.

## Build Mod (ffx-ue5-bridge)
```powershell
.\ffx\build.ps1
# or clean first:
.\ffx\build.ps1 -Clean
```
Location: `ffx/build.ps1`

- Needs the .NET 11 SDK, as Fahrenheit does
- Builds `ffx-ue5-bridge.csproj` (mod, x86 Release) -> `bin/ffx-ue5-bridge.dll`, beside the manifest `Fahrenheit.Sdk` writes from the
  csproj's properties
- `launch_fh.bat` and the harness's `start_ffx` copy `bin/` to the Fahrenheit folder's `mods/ffx-ue5-bridge`, where Fahrenheit
  loads it. `start_ffx` builds the mod first; `launch_fh.bat` does only when it was never built

## Fahrenheit's version
`Directory.Build.props` names the one Fahrenheit release this checkout is for. To upgrade, change its version and its Windows
zip's SHA-256 (the release page shows it); nothing else names a version.
- Building: from NuGet, the mod takes that version's `Fahrenheit.Sdk` and the harness its `Fahrenheit` package
- Running: `install-fahrenheit.ps1` puts that release's `bin` and launcher in the Fahrenheit folder and `ffx-ue5-bridge` in its
  load order, where missing, and fails rather than replace a `bin` that isn't one of the
  releases below. `launch_fh.bat` and the harness's `start_ffx` and standalone `start_ue5` run it, so each worktree gets its
  own version
- Downloads are kept in the Fahrenheit folder's `releases/<version>`. A self-built `bin` put there is used as it is
- It runs on the .NET 11 runtimes, x86 and x64 both

## Build ffx-game-harness
```powershell
.\ffx-game-harness\build.ps1
```
- Build any time, also while the daemon and agents' MCP servers run from `bin/`: it swaps changed files in beside the
  running ones. Plain `dotnet build` fails on their locks
- The daemon restarts onto a new build once no call runs and no recording waits to be collected, keeping the lease and
  the FFX and editor it runs; open sessions' tools follow its catalog with no reconnect. Only a change to the MCP server
  itself (`Mcp/`, `Protocol/`, `instructions.md`) needs `/mcp reconnect ffx-game-harness` in each session
- A tool is one `HarnessMethod` in `ffx-game-harness/Daemon/Methods/`: its name, description, parameters and access
- The main checkout's build is every agent's harness, so build there only once a change is on main. Try one in a worktree
  first: with `$env:FFX_GAME_HARNESS_INSTANCE` set to the worktree's name its commands and MCP server (an `--mcp-config`
  naming its exe, with that variable in `env`) start a daemon with its own pipe and run folder
  (`ffx-game-harness/run-<name>`). A name another worktree already uses reaches that worktree's daemon and tools. It takes
  the real harness's FFX and editor for the user's, and the real one takes its for the user's, so neither drives the other's
- `ffx-game-harness mcp` is the MCP server agents use (registered in `.mcp.json`); its procedure is the
  `ffx-game-harness` skill, `.claude/skills/ffx-game-harness/SKILL.md`
- `ffx-game-harness status | claim | return | stop-daemon` are the user's commands: agents never run `claim`, `return` or `stop-daemon` on the real harness. Scenarios live in `ffx-game-harness/Scenarios/`, runs in `ffx-game-harness/run/`
- Agents testing through the harness don't build by hand: the lease names their checkout (the main one or a worktree), and `start_ffx` and `start_ue5` build and run its mod and its UE5 project

## Harness Viewer
`ffx-game-harness/Viewer` is the user's read-only live view of the harness, running from the main checkout on port 8765
(and Tailscale). Agents never stop or restart it. Working on the viewer: `ffx-game-harness/Viewer/AGENTS.md`.

## UE5 project
`ue5/` is the project, one per checkout, so a worktree builds and runs its own. The harness's `start_ue5` builds it.
- Git holds its C++, config and shaders. `ue5/Content`, `ue5/Plugins`, `ue5/ThirdParty` and `ue5/Mods` are ignored
- `ue5-tools/install-plugins.ps1` downloads glTFRuntime, AMD's FSR and SDL3 where missing or out of date, at the versions it
  names; `start_ue5` and `ue5/build.ps1` run it. Never link a plugin's folder: builds write into it
- `ue5-tools/generate-content.ps1` builds `ue5/Content` from `ue5/ContentSource` and the generators in `ue5-tools/content`; `start_ue5`
  and `ue5/build.ps1` run it after their build whenever those inputs changed since Content was last built. An asset
  edited in the editor is lost at the next run: change its generator, or for an animation Blueprint or retargeter run
  `ue5-tools/content/export_content.py` in the editor and commit the text

## Build UE5 project
With the project's editor closed:
```powershell
.\ue5\build.ps1
```
Installs missing or outdated plugins, builds the editor target and generates `ue5/Content` when its inputs changed. The root's `build.ps1`,
which `BUILD.md` has mod makers run once, builds and installs the mod and Fahrenheit first; it changes the shared Fahrenheit
folder, so agents leave it to the harness.

## Logs
In the Fahrenheit folder:
```
logs\<timestamp>\FfxUe5.UiMirrorModule.log
logs\<timestamp>\FfxUe5.Channels.log
```
`ffx.ShowGameState <subsystem>` in UE5 prints what FFX says now, such as `room`.

# Tools
## Fahrenheit
Fahrenheit is a reverse-engineering project and mod framework for the Final Fantasy X and X-2 HD Remasters.
It provides mappings to FFX functions. These mappings mostly live in its
src/core and for FFX specific functions, in src/core/ffx.

Use Fahrenheit's public functions, `Globals`, structs and events wherever they fit. Before adding an address, offset or
delegate of our own, search its `src/core` for the address and the struct, as its name for a thing often differs from ours.
Only what isn't public there, or is wrong there, goes in the mod: resort to Ghidra for it. Its generated `FUN_` entries
(`call_*.g.cs`) have no signatures, so they don't count.
Mappings worked out in Ghidra go in the mod; offering them to Fahrenheit upstream is the user's call.

## Ghidra MCP

## Coding Practices
Follow Object Oriented Programming, Single Responsibility Principle, Composition over Inheritance, Dependency Injection, self describing code, with proper variable and method names, rather then comments etc.

99% of comments should be short and concise class descriptions. Otherwise comments should only be used for truly unintuitive or reverse engineered arbitrary code.
If you do add comments, prefix them with "Bot: ". Do not write comments about historical issues that are no longer relevant, ex: "X was here, but we moved it cause of Y".

Clean up loggers after a feature is code complete and tested.

An exception is made for proof of concept exploratory work.

# Other
You do not know when day and night is. You do not know my timezone. The ffx logs are in UTC.

The docs/bot directory and comments marked with "Bot: " are written by bots, hardly trustworthy.
