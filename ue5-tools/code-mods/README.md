# Code mods

Loads mods' C++ into the shipped, monolithic game, built by the stock Launcher engine, without a modular build of the
game or a custom engine. A release and a mod each take one command:

```powershell
.\package.ps1 -Version 1.0 -Configuration Shipping       # the game, and what mods for 1.0 build and bind against
.\build_mod.ps1 -Mod MyMod -Release 1.0 -InstallTo <dir>  # MyMod's C++ and content for 1.0, installed into <dir>
```

## How it works

A monolithic game has no DLL exports, so a mod DLL built for a modular game has nothing to bind to. Its debug symbols
still record where every function landed, though.

1. **Release** (`package.ps1`). The game links keeping unreferenced code (`bStripUnreferencedSymbols = false`).
   `write_symbol_table.py` then lists, for every name the engine's and project's modules export in a modular build
   (read from the editor's DLLs), its offset in the game executable (read from the PDB). The table ships in
   `<exe name>.CodeMods/` beside the executable; the PDB does not. `make_import_libs.py` makes the release's SDK from
   the table, in `Releases/<Version>/CodeModSdk`: an import library per engine module, at the path UBT links a
   modular game's module against, so a mod links only against what this release contains, and `GameDlls.txt`, the DLL
   names those links carry. No such DLLs exist.
2. **Mod** (`build_mod.ps1`). A mod is an ordinary plugin in the project's `Mods` folder. A mod with game modules is
   built by the `<Game>Mods` target, the game's own target with `LinkType = TargetLinkType.Modular`, with the SDK's
   `Source` folder on the linker's `LIB` path: a call to something the release lacks fails at link time, naming it.
   The build names the mod and the mods it builds on with `-BuildPlugin`, since a target sharing the engine's build
   environment can't enable plugins itself. Its game DLLs are staged with its cooked content, and in the staged copies
   `hide_game_imports.py` moves the imports from the game past the empty entry that ends a DLL's import list, where
   Windows doesn't look; it would refuse to load a DLL whose imports it can't find.
3. **Game start-up.** The project's `FFXCodeModLoader` module (loading phase `PostConfigInit`) checks the imports of
   each installed mod listed in `Mods/loadorder` against the table, refusing any mod that calls something missing or
   builds on an unlisted mod's C++ (a listed mod with no C++ of its own that builds on one is named as an error), then
   loads the rest through Windows' own loader, which binds their other imports. A DLL load notification points the
   hidden ones at the game's real functions, by name alone, before any mod code runs, and the loader
   registers each mod module with the module manager as if it were linked in,
   so the plugin manager starts it at the mod's own loading phase. An installed mod's plugin is enabled whether or not
   it is listed, and a monolithic game won't start with an enabled plugin's module missing, so the loader takes an
   unlisted mod's modules off its plugin's list: its code never loads, a lookup of its modules finds nothing, as for a
   mod that isn't installed, and the framework ignores its content as it does any unlisted mod's. `Saved/Logs/CodeMods.log` records what loaded and why anything didn't, in every configuration.

`lib.exe` and `link.exe` can't open paths of 260 characters or more, and UBT's library paths run long, so both
commands reach the SDK through a drive letter mapped for the step (`sdk-drive.ps1`).

The project needs two target settings: `WindowsPlatform.bStripUnreferencedSymbols = false` in the game target, and a
`<Game>Mods.Target.cs` that is the game target with `LinkType = TargetLinkType.Modular`; with two game targets,
`DefaultGameTarget` in `DefaultEngine.ini` names the game's.

## Known limits

- **Global shaders.** A mod's `IMPLEMENT_GLOBAL_SHADER` is fatal at start-up ("Missing global shader"): the game's
  global shader map is cooked with the game. Material shaders work; they cook into the mod's pak.
- **`IS_MONOLITHIC` in engine headers.** Mods compile modular, the game monolithic, and a header that changes a class
  under `IS_MONOLITHIC` gives the two different layouts. With `UE_WITH_CONSTINIT_UOBJECT` off (the default), the only
  ones in the runtime's and engine plugins' public headers are `IPluginManager` and `IProjectManager`, each with a
  modular-only virtual (`CheckModuleCompatibility`): a mod's calls to their later virtuals land one slot off.
  Functions present in only one of the builds are caught at link time instead.
- **Header-only code of plugins' exported classes.** The game holds no separate copy of a function it only ever
  inlines, and in a class exported whole (`class FFXBRIDGE_API ...`) a mod imports those too: `StaticClass`, which
  subclassing needs, implicit destructors, functions written in the class. The loader refuses the mod, naming them in
  `CodeMods.log`. The way round is to compile that plugin's headers into the mod, with a header holding
  `#undef FFXBRIDGE_API` and `#define FFXBRIDGE_API`, named by full path in the `ForceIncludeFiles` of the mod's
  `Build.cs`; the plugin's compiled functions still bind to the game's. Data a plugin exports still needs the import.

## Files

| File | What |
| --- | --- |
| `write_symbol_table.py` | PDB publics matched to editor exports → `Symbols.tsv`, and the engine-modules list for the SDK |
| `make_import_libs.py` | The SDK's import libraries and `GameDlls.txt` |
| `hide_game_imports.py` | Hides a mod DLL's imports from the game from Windows |
| `sdk-drive.ps1` | Maps the SDK to a drive letter for the length of a step |

Needs the Launcher engine, whose own Python runs the scripts, and Visual Studio's C++ tools with the Clang tools (for
`llvm-pdbutil`).
