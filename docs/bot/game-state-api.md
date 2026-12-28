# Game state API

The design for serving FFX's game state to UE5 mods, in C++ and Blueprint. The GitHub tickets are only titles: each one
is a stage below, under the same name. Written 2026-12-24 against main e5f74b8e. Stages 1, 2 and 3 are built, and 10 but for what goes into the
subsystems of stages 8 and 9.

## Settled with the user

- **Read only**, but for pausing, and Config once it is built. No other call of a subsystem changes FFX, and none stores a mod's own data. Common writes,
  such as giving an item, may come later as subsystem calls with our FFX code behind them, so that a modder needs no
  Fahrenheit mod.
- **One place to read and write a thing.** When writes come, they go on the subsystem that answers for it: the actor
  subsystem gives an actor's position, and would set it too. Underneath, reading and writing can be classes of their own.
- **Everything is exposed**, also what the player can't see, such as an unscanned enemy's HP.
- **One subsystem per area.** No object gathers or re-exports them.
- **A thing answers for itself.** Where an area has many of something, its subsystem returns the things, and each one answers
  what it is asked: `Member->GetStrength()`, never `Party->GetStrength(Id)`. A list of what is there, such as the actors, isn't
  arbitrary nesting. Grouping some of a thing's attributes under a name FFX doesn't have for them is.
- **Details, not bare ids.** "Yuna cast command 57" arrives with the command's name, description, cost, power and element.
- **Subsystems for what's true now, tables for what's always true.** The subsystems fill in details from FFX's fixed tables,
  and mods can look things up in the same tables. There is no data subsystem.
- **One public channel API under everything.** Our own data uses the calls mods use, with no special cases, so today's
  channels move onto it: with the subsystem that reworks them, or before any subsystem is built if none does.
- **The modder never deals with transport**: no memory, layouts, sizes or timing.
- **Subsystems only serve state.** Spawning stand-ins is a job for separate classes, which use the subsystems as a mod would.
- **No backward compatibility.** Not for old names, today's hubs, older checkouts or the harness. Change every caller in the
  same work.
- **No recovery for lost updates.** The two games run in lockstep. A skipped update is a bug in the gate.

```
FFX memory ─► one reader per area ─► Ue5Channels ═══► channel subsystem ─► one subsystem per area ─► mods, C++ or Blueprint
              a mod's own reader  ─►  (mod DLL)         (FFXBridge)     ─► that mod's own UE5 half
                                                             └─ once ───► FFX's tables ─► the subsystems, and mods
```

Mods normally use the subsystems. A mod's own reader is only for what no subsystem has.

## Subsystems

*Today*: FFXBridge has it, mostly C++ only. *Harness*: read in test runs only (`ffx/src/GameHarness`). *Mapped*: the
address or field is known, not read. *Research*: needs Ghidra.

| Subsystem | Today | Harness | Mapped | Research | Events |
|---|---|---|---|---|---|
| Session | game started, paused, update number, which save, play time | | | | game loaded, new game, saved, paused |
| Actor | position, model, visible, animation and frame, attached to, tint, talking, its stand-ins, motion replaced | | speed, look target, which character | | appeared, left, animation started, talking started or stopped, stand-in appeared or left |
| Room | room number, place name, its level's name, exits, entrance used, previous room, underwater | | | | room left, room entered |
| Level | level name, which parts are replaced, its effects and their stand-ins, lights, fog, walkable ground and its shade, wind | | | | level loading, level loaded, lighting changed, wind changed, effect stand-in appeared or left |
| Camera | position, field of view, fade, battle swirl | | | script driving it, shot cuts | shot cut, script took or gave it back, fade started or ended |
| Player | script holds the player | which actor is the player, ground under them | which character that is | | control gained or lost, character changed |
| Battle | spells being cast, hits of followed effects, stand-ins of spells and effects | HP, MP, statuses, turn order, who acts, targets, command list | stats, elements, overdrive, status turns, encounter, ambush, every hit, drops, rewards | | started, turn, action, hit, combatant changed, defeated, member swapped, ended, rewards, stand-in appeared or left |
| Party | | | joined, front line and reserves, HP, MP, stats, AP, sphere levels, abilities, overdrive modes, kills, aeons | | joined or left, formation, stats, level gained, ability learned |
| Inventory | | | items, key items, gil, weapons, armour, gear abilities, who wears it | | item, gear or gil changed, equipped |
| Story | | story progress | primers, Jecht spheres, celestials, optional aeons unlocked, airship places, affection, captures, any script variable | | progressed, watched variable changed |
| Dialogue | | its choices, cursor | text of each window, voice line | who is speaking | line shown or closed, choice offered or made, voice started |
| Cutscene | | event number | movie playing, movie frame | scene or short talk | scene or movie started, ended |
| Interaction | in reach, talking to, chests, save spheres, shops, and their contents | | | | in reach, left reach, started, ended, treasure received |
| Sphere Grid | open or not, which of the three grids, its nodes and links, who activated them, where each character stands | | | | opened, closed, node activated |
| Sound | which music plays | | | | music started or stopped, sound effect started |
| Menu | | pause menu, save list, battle lists, popups, cursor | HUD showing | other submenus | opened, closed, cursor moved, HUD shown or hidden |
| Config | | | the game's language, FFX's settings | which settings its Config menu has, what writing each one takes | setting changed |

Out of scope: minigames while they run, arena unlocks, random numbers, enemy AI.

A value lives in one subsystem, the one for the thing it is about. Room has where the player is, and
Level what the place FFX shows is made of, its effects too. An actor is the same in any room and in battle, so actors have
their own subsystem.
- **Script holds the player** is one flag in FFX, set for scenes, talks and chests alike. Player has it, and it doesn't mean
  "cutscene".
- **Wind** is one global value in FFX, but each room's script sets it, so Level has it, with the light and fog.
- **Talking** is one flag per actor, for the moving mouth. Actor has it. It doesn't tell whose line is showing.
- **The player** is to actors what a PlayerController is to its Pawn. Player says which actor is the player's now, and Actor
  has its place, model and the rest.
- **Dialogue choices** are Dialogue's. Menu has every other menu.

These look the same and aren't:
- **Aeons:** Party has each one's stats and joined flag (`PlySave`). Story has the save's separate unlock flags for Anima,
  Yojimbo and the Magus Sisters.
- **HP:** the save (`PlySave.hp`) and the battle (`ChrRam.current_hp`) each store it. When FFX copies one to the other isn't
  known, so Party and Battle both have it.

### Replacements

What stands in for a thing is a fact about that thing, so its own subsystem answers it: Actor for actors, weapons and
motions, Battle for spells and battle effects, Level for room parts and the room's effects. Where Blueprints stand in, the
subsystem answers both ways, which Blueprint replaces this actor and which actor this Blueprint replaces, and lists what adds
to it as well.

The subsystems only remember the link:
- `UFFXReplacementSubsystem` decides which stand-in wins, and turns stand-ins on and off, as today.
- The spawning classes create and remove stand-ins, and tell the subsystem.

This state starts in UE5, so it doesn't use the channel API.

### Rules every subsystem follows

- Its class is `UFFX<Area>Subsystem`, such as `UFFXBattleSubsystem`: Unreal's own word for one shared object.
- It answers questions and sends events, with one function for each thing, named after it: `IsPaused`, `GetExits`. A write is a
  function beside its read. Where there is one of a thing, the subsystem is that thing, so `Room->GetId()`, with no
  `Room->GetState().Id`. Where there are many, it finds them and they answer: see "Things there are many of". Each fact has
  one home. An event about a room says which by its number and level, as nothing but Room is the room. All subsystems
  update first, then events fire, before actors tick, so a handler can ask any subsystem and sees the same update.
- A subsystem works its data out when it's asked, and keeps it until its channel changes. To fire events it compares small
  state with the last update's each time. Large state, such as lighting, it only checks for a change, and works it out for
  the event when something listens.
- Ids are FFX's own. A command, item, gear ability, monster or character comes with its id and its details filled in, in
  state and events alike. Positions are world transforms in centimetres.
- FFX is always there. The game mode holds play until FFX is in a room, so from `BeginPlay` on every question has an answer
  and returns it directly. Only a real question returns a bool, such as whether there is ground at a point or a command of
  that id. Asking before play began is an error.
- It is one place to ask, and thin. Battle, the biggest, has classes of its own behind it for hits, turns, rewards and so on.
  What a mod does with the state, such as making a character wet, is never its job.
- `UCLASS(MinimalAPI)` with functions exported one by one and no bodies in headers. Whole-class exports make the packaged
  game refuse some code mods.
- `ffx.ShowGameState <subsystem>` prints it on screen, as `ffx.ShowMotions` does for motions.
- Loading a save fires `OnGameLoading` and then `OnGameLoaded` alone, not a change for every value. A new game does the same
  with `OnNewGameStarting` and `OnNewGameStarted`.
- An event ending in -ing fires as FFX sets off to do it, one in the past tense once it is done.
- `UFFXActor` links actors, combatants, the player, speakers and stand-ins. Battle numbers link combatants to party
  members: 0-6 the party, 7 Seymour, 8-17 aeons, 20-27 monsters.

### Things there are many of

A subsystem's `GetX` and `GetXs` return objects, and everything about an X is a function of X. No function of a subsystem takes
an id, number or handle to answer about the thing it names. Finding one is what the subsystem is for: `GetMember(CharacterId)`,
`GetActorOf(StandIn)`. A question about the area itself stays there, also when it names a row of FFX's
tables: `Inventory->HasKeyItem(Id)`, `Story->GetCaptureCount(MonsterId)`.

| Class | Found through | Answers, among the rest |
|---|---|---|
| `UFFXPartyMember` | Party, aeons too | HP, stats, abilities, overdrive, whether it is in the front line; its weapon and armour (Inventory's work), affection and celestial weapon (Story's), sphere grid node (Sphere Grid's) |
| `UFFXGear` | Inventory | name, abilities, slots, power, its owner as a party member, whether it is equipped |
| `UFFXActor` | Actor | place, model, animation, look, holder and what it holds, stand-ins, its party member |
| `UFFXCombatant` | Battle | HP, statuses, stats; its actor, its party member |
| `UFFXSpellCast`, `UFFXBattleEffect` | Battle | details, whose it is, stand-ins |
| `UFFXFieldEffect` | Level | details, whether it is replaced, stand-ins |
| `UFFXInteractable` | Interaction | what it is, place, in reach or not |
| `UFFXSphereNode` | Sphere Grid | what it holds, place, who activated it, the nodes it links to |

- They are `UObject`s, as Blueprint can't call functions on a struct. They are read only, and only their subsystem makes them.
- **One object for one thing**, for as long as it exists: asking twice gives the same object, so `==` works and a mod can keep it.
  It answers with what is true now, not when it was got. C++ keeps one, or a struct that names one, in a `UPROPERTY`, or Unreal
  may free it.
- **An object never becomes another thing.** When FFX gives an actor's slot to another model, that is a new `UFFXActor`. One that
  can go away has `IsPresent()`. Once gone, what it was stays as last known, such as an actor's model, place and character. What
  it is doing or linked to ends: it isn't visible, talking or replaced, its speed is 0, and it has no stand-ins or holder.
- **A room's effect lasts as long as its level**, also while FFX has it stopped, as it can run again.
- **Things link to things**: `Combatant->GetActor()`, `Battle->GetTurnOrder()` as combatants, `Player->GetActor()`. A link that may
  lead nowhere returns null, such as a monster's party member.
- **A fact only some of them have** returns a bool beside its value, such as a member's celestial weapon: Seymour and the aeons
  have none, which isn't the same as one not found yet. It is no error to ask.
- **Events hand over the same objects**, so a hit names its combatants, not their numbers. `FFFXEffectContext`, which
  effect stand-ins read, does too: Battle's stage changes its characters, and the actor stage its field effect,
  which answers with the actor it is bound to, as that one may be no combatant.
- **A combatant's body is its actor's**: place, model points, size and height are asked of `Combatant->GetActor()`. Battle has
  only what a fight adds, such as its home position.
- **The object is as thin as the subsystem.** What it answers may come from another area, whose code still works it out.
- **A struct is for what doesn't change**: a row of FFX's tables, such as `FFFXCommand`, or a moment, such as a hit. An item
  and how many are held is one too: how many now is Inventory's to answer, `GetItemCount(ItemId)`.
- FFX's ids stay readable, `Member->GetId()`, for mods that save them or use FFX's tables. `FFFXActorHandle` is no longer public.
- Each class comes with its own subsystem's stage. A link between two stages is added by whichever lands second, so none
  makes a placeholder for a class that isn't on main yet.

## FFX's tables

FFX's static data, which the subsystems use under the hood. The tables cross to UE5 once. After that FFX sends only ids, and
the subsystems fill in the rest, so updates stay small and mods still get everything about a thing. Mods can read the tables
too.

```
FFX's static data ───── once ─────► FFX's tables ── Get FFX Command ──► mods
                                         │ details of 57
                                         ▼
Yuna cast command 57 ─ on change ─►  Battle subsystem ─ Yuna cast Fire ──► mods
```

If the answer depends on what's happening in the game, it belongs in a subsystem. If it's the same on any save at any moment,
it's a table. A room's exits never change, but which room you're in does, so Room has them.

| Table | Today | Research |
|---|---|---|
| Commands | name, description, cost, power, element | |
| Items | name, description, effects, base price | |
| Gear abilities | name, description, effects, base price | |
| Monsters | name, base stats | |
| Characters | name | |

### Lookups

For what no subsystem is showing: a bestiary, or a mod that names an item itself.

| Struct | One by id | All of them |
|---|---|---|
| `FFFXCommand` | `Get FFX Command` | `Get All FFX Commands` |
| `FFFXItem` | `Get FFX Item` | `Get All FFX Items` |
| `FFFXGearAbility` | `Get FFX Gear Ability` | `Get All FFX Gear Abilities` |
| `FFFXMonster` | `Get FFX Monster` | `Get All FFX Monsters` |
| `FFFXCharacter` | `Get FFX Character` | `Get All FFX Characters` |

- The subsystems use the same structs: the command in "Yuna cast Fire" is the `FFFXCommand` that `Get FFX Command` returns.
- One by id returns false when FFX has no such id.
- A new lookup needs a fixed FFX table behind it.
- No search by name, as names change with the game's language.

A monster's details are its base stats. What it has now, such as its HP, is Battle's.

## Channel API

`Ue5Channels` in the mod's DLL (`ffx/src/Channels`), `UFFXChannelSubsystem` in FFXBridge (`Channels/FFXChannelSubsystem.h`), which
Blueprint has as nodes too. The layout both sides share is `ChannelLayout.cs` and `FFXChannelLayout.h`.

A mod's code makes the same calls in both games, and every kind goes both ways. The classes behind them match too, name by
name.

| Kind | For | Open | Sender | Receiver |
|---|---|---|---|---|
| State | the latest value: the battle, the room, what UE5 asks FFX to hide | `SendState<T>(name)`, `ReceiveState<T>(name)` | `Set(value)`, `Clear()` | `TryGet(out)`, `Changed` |
| Events | what happens, each one once and in order: every hit | `SendEvents<T>(name)`, `ReceiveEvents<T>(name)` | `Send(value)`, false while the other game isn't there or is still loading | `Received` |
| Store | large pieces by key that rarely change: skeletons, motion banks, realized models | `SendStore<T>(name)`, `ReceiveStore<T>(name)` | `Set(key, piece)`, `Remove(key)` | `TryGet(key, out)`, `Keys` (`GetKeys` in C++), `Changed` with the key |

```csharp
record struct Blitz(int HomeScore, int AwayScore, float Clock);

_match   = Ue5Channels.SendState<Blitz>("blitz-hud.match");            // once, in the module's init
_addTime = Ue5Channels.ReceiveEvents<AddTime>("blitz-hud.add-time");
_addTime.Received += OnAddTime;
_match.Set(ReadMatch());                                               // anywhere in FFX's tick
```
```cpp
Match   = Channels.ReceiveState<FBlitz>("blitz-hud.match");            // once; FBlitz is a USTRUCT with the same field names
AddTime = Channels.SendEvents<FAddTime>("blitz-hud.add-time");
Match.Changed(this, [this] { ShowScore(); });
AddTime.Send({ 30.f });
```

Blueprint names the channel in each node instead: `Set State`, `Clear State`, `Get State`, `Send Event`, `Get Events` (those
of this frame's update), `Set Stored`, `Remove Stored`, `Get Stored`, `Get Stored Keys`.

- **Callbacks** (`Changed`, `Received`) run as what was sent comes in: in UE5 before anything ticks, in FFX as its next step
  begins, also while paused. Every channel is read before the first one runs, so a handler finds all of them at the same
  update. `Changed` calls a handler as it subscribes when there is a value already, or once for each key of a store. When the
  other game stops, its state and stores are gone, and `Changed` says so.
- **Blueprint** has one event, `On Received`, once for each of FFX's steps, also while paused. Reading `Get Events` from it
  misses none; reading from Tick misses those of a frame the actor doesn't tick in.
- **Events** go only to a receiver of the session they were sent for, so a game that restarts never gets old ones.
- **Format:** field names and types cross once, when the channel opens. After that only values cross. The receiver matches the names
  to its struct once and keeps the result. Numbers, enums, text, nested structs and lists. An enum may be of a smaller type
  where it's received, as a C# one is an int and a Blueprint one a byte; a number too large for it is an error. Not JSON, see
  the timing below.
- **Sent on change:** the API compares and writes only when a value differs, so callers may `Set` every update.
- **Prepared on boot:** a channel prepares its packing code when it opens, as FFX starts, so the first send of a battle
  doesn't cause a hitch.
- **Growth:** written in place while it fits, else a new section about twice the size replaces it, as `GenerationalSection`
  does today. Nothing has a fixed capacity.
- **Address space:** FFX is 32-bit (large address aware, so 4 GB). State stays mapped. A store maps a piece only while it writes or
  reads it.
- **Timing:** a mod calls `Set` anywhere in FFX's tick, and UE5 has the value in the tick that follows. `Set` packs it
  at once, so its lists can be reused.
  Once every mod's `PostUpdate` handler has run, the bridge sends what was set last and signals ready (`GameUpdate`). A hook
  of ours on `Sg_MainLoop` would run inside Fahrenheit's, which raises the event and loads last, so `GameUpdateModule` hooks
  `FUN_0042fa00`, the call after FFX's update loop. That loop, `FUN_00822840`, can't be hooked: it jumps back into the bytes
  a hook replaces. FFX updates after its frame step returns, so a step that never gets to it is ended as the next begins.
  One without an update, as while paused, sends too, so a mod can answer UE5 then, and UE5 keeps the last frame.
- **Several updates in one step:** FFX does this to catch up, mostly around loads. UE5 gets them as one: state is the last
  value, events are all of theirs in order.
- **A slow FFX tick:** UE5 waits 12 ms at most, then draws a frame with the values it has, and takes the new ones once FFX is
  done.
- `ffx.ShowChannel <name>` in UE5's console prints any channel as text.
- **Names** start with the mod's id, and `ffx.` is ours: only structs of the bridge's own can be sent under it. Case counts, in store keys too. Opening a channel again with
  the same kind and struct gives the one already open. Sending one name as two kinds or structs, receiving it as another
  kind, or asking for a field that isn't sent, is a clear error in the log. Receivers may each use a struct of their own.
- **What is wrong** is in the logs: the Fahrenheit folder's `logs/<timestamp>/FfxUe5.Channels.log`, and UE5's
  `Saved/Logs/Channels.log`, which the released game writes too. A receiver nothing sends to is named after about ten seconds.
- **Threads:** the game thread only. A send from another, such as FFX's draw thread, is ignored, with an error.
- **Releases:** the game leaves out a mod whose C++ was built for another release, as a changed class would send its calls astray.
- `Ue5Channels` and the senders and receivers it opens are the only public part of the DLL. The rest stays internal.
- Fahrenheit loads one shared copy of each mod's DLL, so a mod can call ours directly. `EXCEPTIONS.md` lets it use any
  licence.

### What the timing test showed

Branch `worktree-channel-poc`, commit 64e47045, 2026-12-24. Local only, not for merging. Every stat of all 31 battle slots,
sent on each update of battle bsil05_00, UE5 in the editor. One run without the gate fix, one with it.

| Average per update | JSON, 36 KB | Raw struct, 10 KB |
|---|---|---|
| FFX: build and write | 0.07-0.11 ms, up to 21 ms once as a battle loaded | 0.004 ms |
| UE5: read into a struct | about 2.2 ms | 0.002 ms |

- Reading and comparing all 31 slots took about 0.004 ms. The record didn't change while a menu waited, and changed in 18 to
  20 of 300 updates around an attack.
- Matching by name, as built, both games running: FFX's half took 0.019 ms with every other channel's (0.11 ms at most in a
  steady battle, and 0.14 ms for its first send as one loads), UE5 0.003 ms to copy and 0.009 ms to read into a
  struct. Stage 1 aimed under 0.5.
- UE5 missed 19 FFX updates through a load, a battle and an attack, and none on the same route with the gate fix.
- After FFX restarted, UE5 kept reading the old game's battle until the next battle, as nothing had replaced it.

### What every subsystem at once would cost

Simulated 2026-12-26 on stage 1's channels (3fa3517c) in the live game, UE5 in the editor, one room (bsil05) and one battle
(bsil05_00) waiting at its command menu. About 80 KB, the size expected of the subsystems, mostly read from FFX's memory. Not
in it: the actor and camera subsystems, about 0.02 ms at today's cost, filling in details from FFX's tables, and the mods'
own handlers for events.

| CPU per update, both sides | Field | Battle |
|---|---|---|
| Today's channels for state that moves into subsystems, actors included | 0.10 ms | 0.07 ms |
| Simulated, nothing asks | 0.019 ms | 0.025 ms |
| Simulated, every subsystem read and compared for events | 0.038 ms | 0.050 ms |
| The same, skipping subsystems whose channel didn't change | 0.026 ms | 0.032 ms |

- FFX's side is 0.018 ms in the field and 0.024 ms in battle of each simulated row. UE5 waits on it, so it matters as much
  as UE5's own.
- Battle's first send took 3.2 ms, and 0.24 ms once prepared. Preparing seven channels took 44 ms as FFX started.
- Most of UE5's cost today is working out every room and battle effect on each update, though no mod uses them. The
  subsystems must not: that work waits until something asks.
- Values were mostly copied from memory. One that FFX has to work out costs more, so time each subsystem as it is built.

## Stages

1, 2 and 3 come first, in that order. 4 to 9 don't depend on each other and are in the order to build them. 10 is last.

### 1. build a public channel API between ffx and ue5

The whole API, proven on two channels, so that its calls can be judged and changed while little depends on them.

Built 2026-12-24. The scene (now `ffx.level`) and `ffx.actors` are on it.

1. Build the format and time it with the battle above, before anything else. The aim is well under 0.5 ms per update, both
   sides together.
2. Close the frame gate's gap: a slow FFX step could be released over before UE5 had picked it up. Now
   `FFXFrameClock::TakeTickDue` holds the release while `HasUnselectedRelease()`. A step that never signals ready must not
   hang the gate.
3. Signal ready once every mod's `PostUpdate` handler has run.
4. Add the kinds, then move Scene and ActorPlacement, among the lightest and heaviest channels.

Done when:
- UE5 reads every update once through a load, a room change and a battle.
- A mod that loads after the bridge sets a value in `PostUpdate`, and UE5 has it in the tick that follows.
- After FFX restarts, or once data no longer exists, `TryGet` returns false.
- A struct that doesn't match is one clear error in the log. UE5 may ask for fewer fields than are sent.
- A debug command prints any channel as text.
- Frame time matches main in a battle and a busy room.

### 2. move the channels no later stage reworks onto the channel API

A commit per area, deleting the old layouts.

| Moves | Channels |
|---|---|
| FFX to UE5, state | KeyBindings, Rumble |
| FFX to UE5, stores | Skeletons, MotionBanks, RealizedModels |
| UE5 to FFX, state | Suppression, RealizationRequests, AudioLevels, Pause |

The API itself became the same on both sides here: stores and events go both ways, and UE5 has handles and callbacks too.

The others move with the subsystem that takes them over, so that they change once, not twice:

| Stage | Channels |
|---|---|
| 3 | Wind, RoomLights, RoomShade |
| 4 | Spells, BattleEffects |
| 8 | ActorAnimation, FieldEffects |

The harness's channels stay as they are here. Each of its readers in `ffx/src/GameHarness` becomes a subsystem's reader, and
runs in every game, in the stage that builds that subsystem, so harness and subsystems show the same values. The first one
needs a C# reader of the API for the harness's daemon. What the harness writes, its commands and trace requests, is the
harness's own and never goes in the channel code.

The editor tools' DevDump and LevelExtract stay as they are too: they are for development only and run with no game playing,
when no world has the channels.

FrameGate, EarlyFrame, EffectFrames, FrameLayers, GameAudio and Input stay as they are: clocks, pictures and streams.

Done when only the channels of the harness and the editor tools, and those left to stages 3, 4 and 8, have a layout of their
own, pause and audio levels still reach FFX while it isn't updating, and frame time matches main in a battle and a busy room.

It conflicts with any open branch that touches a channel, so start it when few are in flight.

### 3. add session and level subsystems, and ffx's tables

Built 2026-12-27, in `ffx/src/GameState` and FFXBridge's `GameState` folders. Below the plan is what was settled and found.

The pattern the other subsystems follow. The level subsystem takes over the wind, and `UFFXWeatherHub` goes. It takes over
the room's lights and shade too, which only `AFFXRoomLights` reads today, and answers how lit a point on the ground is.
`AFFXRoomLights` and the wind component then read the subsystem. The Wind, RoomLights and RoomShade channels move onto the
channel API here, and their old layouts go.

The tables and their lookups come with them, as the battle subsystem fills in details from the tables.
Check first whether FFX has every monster's stats in memory, or loads them per battle. If per battle, `Get All FFX Monsters`
needs them read from FFX's files.

Done when all of them work from C++ and Blueprint in a packaged game, and one `OnGameLoaded` fires for FFX's own load screen
as well as the harness's direct load.

Settled with the user:
- **Room and Level are two subsystems.** `UFFXRoomSubsystem` is where the player is in the world: FFX's number, place name,
  entrance, exits, underwater. `UFFXLevelSubsystem` is the place FFX shows: its name, ground, lighting, wind and what UE5
  replaces of it. "Level" because a modder replaces FFX's `bsil05` or `bsil05_a` with a UE5 level named after it.
- **A battle doesn't leave the room**, so no room event tells of one. It often brings its own level, and then Level answers for
  that one and `OnLoading` and `OnLoaded` fire. 37 rooms have battles on the room's own level, and `slik02` has one on `slik11`,
  so a level's name doesn't say whether there is a battle.
- **What each mode has of its own isn't Level's.** FFX keeps a room's underwater flag in the save and a battle's in its
  encounter file, so Battle is to have its own `IsUnderwater`.
- **The level director shows Level's level and keeps the room's loaded**, as a battle ends back in it, and the next one's.
- **`OnGameLoaded` comes once, when the save's room is in**, with no other event for the load but `OnGameLoading`.
- **As FFX sets off**: Room's `OnLeaving` and `OnEntering`, `OnGameLoading`, `OnNewGameStarting`. All but `OnLeaving` give the
  next room's id and, where its event file names one, its level. Room still answers for the old one. The level director loads
  ahead on them, as a mod can.
- **Pausing is Session's**: `IsPaused`, `OnPausedChanged` and `SetPaused`, the one call that changes FFX so far, which the
  pause key and the menu use. There is no pause subsystem.
  It is one pause, whoever began it: FFX's own Pause key (`FfxPauseScreen`) pauses UE5 too, and `SetPaused(false)` ends
  either. The menu opens only for `SetPaused(true)`. FFX's main menu isn't a pause.
- **A character's name** is what the player set, else FFX's in the game's language, and is sent again when it changes. The
  id is what stays the same.

| Channel | Is |
|---|---|
| `ffx.session` | what `UFFXSessionSubsystem` serves; its counts of loads, new games and saves become the events |
| `ffx.room` | the room and its level, the place's name, the room before and the entrance used, underwater |
| `ffx.room.exits` | in FFX's units; `UFFXRoomSubsystem` turns them into the world's when asked |
| `ffx.room.next` | the room FFX is on its way to, which becomes the events ending in -ing |
| `ffx.level` | the level FFX has loaded and the one it is about to load, for the next room or a battle |
| `ffx.level.ground`, `.lighting`, `.wind` | in FFX's units; `UFFXLevelSubsystem` turns them into the world's when asked |
| `ffx.player` | whether a script holds the player, for the player subsystem of stage 8 to take over |
| `ffx.tables.commands`, `.items`, `.gear-abilities`, `.monsters`, `.characters` | FFX's tables |

- A table is a state holding all its rows, not a store: a store keeps a section of shared memory for each key, and there
  are hundreds of rows.
- Every monster's stats are in memory from the title screen on.
- A new game raises no signal in FFX: it is a game coming into play with no save loading.
- FFX has two lists of levels, rooms' and battles' own. A battle's level number (`Btl.battlefield_id`) is known as the battle is
  queued, about 0.4 s before the level is in; its flag 0x400 says it is from the battles' list. A room's (`now_eventjump_map_no`)
  is in its event file, and in the save from when the room is set up, also when a scene goes straight into a battle elsewhere.
- FFX's number for a room and its save already name the next room while the last one is still shown, so `RoomArrival`
  says when the room is in.
- The harness reads the exits and the ground from these channels.
- Underwater is FFX's own mark on a room that is water all through, such as `cdsp08`. It is false in a room with air above
  its water, also while the player swims.

Fahrenheit maps `Command`, `AutoAbility`, `KeyItem`, `Shop`, `Treasure` and `MonStats`, and has `MsGetComData`,
`MsGetRomAbility` and `TkMsGetRomItem`.

### 4. add a battle subsystem and per-actor events

`BattleReportSource` already reads the battle, for the harness only. `Chr` and `ChrRam` in Fahrenheit map nearly every stat.

`UFFXSpellHub` and `UFFXBattleEffectHub` read casts and effects, and also spawn their stand-ins. The battle subsystem takes
over the reading. The spawning becomes classes of its own that listen to it. The Spells and BattleEffects channels move onto
the channel API here, and their old layouts go.

An event about one character can be heard for that character alone. `Battle->OnHit(this)` gives a stand-in only the hits on
the character it replaces, and `OnAnyHit` gives everyone's. In Blueprint it is one node, `Listen For Hits`, with an output
that runs on every hit. There is no component to add.

Only for what a stand-in reacts to, not for every event: hit, turn started, HP changed and defeated on Battle, started or
stopped talking on Actor. The filter is written once, and every subsystem uses it.

A hit carries its own elements, as the command's miss the ones a weapon adds, and there can be several. Not yet found in FFX:
look for them beside the damage in the hit hook.

Done when the subsystem matches the harness in the same update through a whole battle, and every hit fires, also several in
one update and from poison, regen and counters. Hits come from a hook, as comparing HP would merge two in one update. Today's
hook keeps only the effects and spells it follows, so it has to widen.

`battle_state` is 0 with no battle, 4 to 9 and then 0x22 from when one is queued until its level is in (`LevelSource`), 1 fighting,
then 2 and 25-31 while ending, then 0 (`ffx-battle-state.md`). The results screen comes after that, so results is a state of its
own.

### 5. add a guide and example mod for the channel API

A guide and an example mod with code in both games, using only what is public. Done when it works from the released
download in both directions, and the log says which half is missing when one is. Check whether a struct made in Blueprint
matches by its shown names in a packaged game.

### 6. add party and inventory subsystems

Fahrenheit maps the save data. Settle first whether the save's HP follows a fight or only its end. Done when both subsystems
are right after a battle, a shop, a chest and a loaded save.

### 7. add a story subsystem

Story progress and script variables by FFX's ids, plus any save byte by its offset, for flags nobody has named. Done when
they match the harness across a story scene and a loaded save.

### 8. add actor, player and camera subsystems

`UFFXActorHub` reads FFX's actors, spawns their stand-ins and builds poses. Split it: the subsystem keeps the state, and
spawning and poses become classes of their own that use it. `UFFXFieldEffectHub` splits the same way, with the level
subsystem serving which of the room's effects run. The ActorAnimation and FieldEffects channels move onto the channel API
here, and their old layouts go, the last ones left.

Done when positions match FFX's in the same update, stand-ins still work in the mods here, and frame time matches main in a
battle and a busy room.

### 9. add dialogue, cutscene and menu subsystems

Only what is mapped. Done when each line, choice, scene and menu fires once, through a story scene and the pause menu.

### 10. add interaction and sphere grid subsystems, and what else ffx still hides

Reverse engineering first. Both subsystems wait on it, as the table shows. The rest goes into the subsystems that exist by
then: base prices, who is speaking, scene or short talk, shot cuts, other submenus. Music and sound effects get a subsystem
if FFX's start of each track is found. Note here whatever isn't found, with what was tried.

Built 2026-12-28: `UFFXInteractionSubsystem`, `UFFXSphereGridSubsystem`, `UFFXSoundSubsystem` and the base prices. The user has
not looked at these choices, which are the building agent's:
- **Sound is one subsystem** for music and sound effects. FFX knows both by number only, so neither has a name.
- **In reach is one thing or none**: what Cross would pick, by FFX's own test. `GetInteractables` has all of the room's.
- **Treasure received is what `MsFieldItemGet` gives**: chests and most gifts, saying which. Key items, gil and battle items
  that scripts give by other calls (Std 0x10D, 0x15F, 0x136, 0x137, Btl 0x0ED) raise nothing.
- **Sphere Grid answers while the grid is closed too**, from the save. Places on it are in the grid's own units, y down.
- **A node carries its details**, and there is no lookup for kinds of node.

| Channel | Is |
|---|---|
| `ffx.interaction` | what is in reach, what the player is talking to, and a count of talks begun |
| `ffx.interaction.things`, `.places` | the room's interactables and what they hold, and where they are, which changes more often |
| `ffx.interaction.treasure` | events |
| `ffx.sphere-grid`, `.nodes`, `.layout` | open, which grid and who stands where; who activated each node; the grid's nodes and links |
| `ffx.sound.music` | the track's number |
| `ffx.sound.effects` | events: number, volume, pan |
| `ffx.tables.sphere-node-kinds` | what each kind of node gives |

Found:
- **What a thing is comes from its script.** The entry point Cross runs opens a chest, a shop or the save menu by calls with
  constant arguments (`TalkScript`). Scripts point the request elsewhere as they go: an opened chest's is an empty entry point,
  so it is out of reach and still listed.
- **A shop's prices** are the base price times a percentage the talk script sets just before it opens the shop (Std 0x225).
  Some scripts work it out, as in `genk05`: until the shop
  opens the price given is at 100%.
- **Mod side cost** per update: interaction 0.010 ms, sphere grid 0.0015 ms, sound 0.001 ms. The first read of a room's
  scripts took up to 18 ms once as a save loaded, and of the grid's file 6 ms.

For the camera subsystem (stage 8), watched through one scene in `guad00`:
- **A script drives the camera** while a scene's camera is awake. A view keeps up to four cameras at VA 0x11381A8, 8 bytes each:
  a handle, then a byte that is 1 while it sleeps. Bits 16-19 of the handle are its rank, 1 for the room's own and 3 for a
  scene's. Rank 3 was awake from the scene's start and went to sleep a tick before the player had control back. A chest,
  a shop and a talk left it alone. A room can hold a rank 3 camera that is asleep.
- **A shot cut** moves the eye and the aim in one tick while the script drives; between cuts they stood still or slid. All
  seven of the scene's cuts showed as one jump, 4 to 212 units for the eye. FFX sets a camera at once in `FUN_007bf940` and
  begins a slide in `FUN_007bde50`: hook those rather than guess from distance. That is from reading the code: neither has
  been hooked yet.

For the dialogue, cutscene and menu subsystems (stage 9):
- **Who is speaking** is the first line of the window's text, which FFX lays out apart. In the window, +0x22 is 1 when there is
  such a line and +0x24 is the name's length: 7 for Tromell, 5 for a party member, 0 for a shopkeeper with no name. +0x28 is where
  the words begin. It is a name, not an actor.
- **Scene or short talk:** both hold the player, with the same flags. Interaction's `GetCurrent` tells them apart: a talk, chest,
  shop or save sphere has one, and a scene, which nobody pressed Cross for, has none. Seen in one scene. A scene that begins
  from a talk would still count as the talk; an awake rank 3 camera may tell those.
- **Which menu is open** is a bit mask at VA 0x18408EC, bit n for menu n: 1 the main menu, 12 a gear shop, 13 an item shop,
  14 naming, 15 saving, 17 battle results, 19 the sphere grid.

Not found:
- **Which actor speaks.** The window holds no actor. Actor's talking flag is the likely answer, not checked against a scene.
- **How long FFX waits with a sound effect it starts late** (`FUN_0067a2f0`): what its last argument counts in. The event
  comes as FFX asks for it.
- **Names for music and sound effects.** Only numbers reach the calls that start them.

### 11. add a config subsystem

For a settings menu, whether it replaces FFX's or adds rows to our Esc menu. Each setting has its read and its write side by
side, such as `AreSubtitlesOn` and `SetSubtitlesOn`, and one event tells of a change made in either game. The language is read
only, as it is set when the game starts.

Find out first:
- **Which settings FFX's Config menu has.** Take the list from the menu. Fahrenheit's names for the save's bits
  (`SaveData.config`, `soundtrack_type`) include some that may not be in it, such as stereo.
- **What a write takes.** The save's bit may be enough for some; others may need FFX's own function called.

FFX keeps its settings in the save, so loading another one changes them. Done when each setting changed in one game shows in
the other and does what it says.
