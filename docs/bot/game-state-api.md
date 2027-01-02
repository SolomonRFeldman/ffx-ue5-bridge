# Game state API

The design for serving FFX's game state to UE5 mods, in C++ and Blueprint. The GitHub tickets are only titles: each one
is a stage below, under the same name. Written 2026-12-24 against main e5f74b8e. Stages 1, 2, 3, 6 and 8 are built.

## Settled with the user

- **Read only**, but for pausing, and Config once it is built. No other call of a subsystem changes FFX, and none stores a mod's own data. Common writes,
  such as giving an item, may come later as subsystem calls with our FFX code behind them, so that a modder needs no
  Fahrenheit mod.
- **One place to read and write a thing.** When writes come, they go on the subsystem that answers for it: the actor
  subsystem gives an actor's position, and would set it too. Underneath, reading and writing can be classes of their own.
- **Everything is exposed**, also what the player can't see, such as an unscanned enemy's HP.
- **One subsystem per area.** No object gathers or re-exports them.
- **A thing answers for itself.** Where an area has many of something, its subsystem returns the things, and each one answers
  what it is asked: `Member->GetHp()`, never `Party->GetHp(Id)`. A list of what is there, such as the actors, isn't
  arbitrary nesting. Grouping some of a thing's attributes under a name FFX doesn't have for them is. A member's stats and overdrive are
  objects of their own all the same, agreed with the user, as each is several facts that are used together.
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
| Actor | position, model, visible, animation and frame, attached to, tint, babbling, speed, swimming, look target, its stand-ins, motion replaced | | | | appeared, left, animation started, swimming started or ended, babbling started or stopped |
| Room | room number, place name, its level's name, exits, entrance used, previous room, underwater | | | | room left, room entered |
| Level | level name, which parts are replaced, its effects and their stand-ins, lights, fog, walkable ground and its shade, wind | | | | level loading, level loaded, lighting changed, wind changed |
| Camera | position, field of view | | | script driving it, shot cuts | shot cut, script took or gave it back |
| Player | script holds the player, which actor is the player | | | | held by a script or released |
| Battle | spells being cast, hits of followed effects, stand-ins of spells and effects | HP, MP, statuses, turn order, who acts, targets, command list | stats, elements, overdrive, status turns, encounter, ambush, every hit, drops, rewards | | started, turn, action, hit, combatant changed, defeated, member swapped, ended, rewards |
| Party | joined, frontline and backline, HP, MP, stats, AP, sphere levels, abilities, overdrive gauge and modes, enemies defeated, aeons | | | | joined or left, formation, HP or MP, stats, sphere level gained, ability learned, gear put on or taken off |
| Inventory | items, key items, gil, weapons, armour, gear abilities, who wears it | | | | item, key item, gear or gil changed, customized |
| Story | | story progress | primers, Jecht spheres, celestials, optional aeons unlocked, airship places, affection, captures, any script variable | | progressed, watched variable changed |
| Dialogue | | its choices, cursor | text of each window, voice line | who is speaking | line shown or closed, choice offered or made, voice started |
| Cutscene | | event number | movie playing, movie frame | scene or short talk | scene or movie started, ended |
| Interaction | | | | in reach, talking to, chests, save spheres, shops, and their contents | in reach, started, ended, treasure received |
| Sphere Grid | | | open or not, which of the three grids (`SaveData.config_grid_type`) | active nodes, who activated them | opened, closed, node activated |
| Menu | | pause menu, save list, battle lists, popups, cursor | HUD showing | other submenus | opened, closed, cursor moved, HUD shown or hidden |
| Config | | | the game's language, FFX's settings | which settings its Config menu has, what writing each one takes | setting changed |

Out of scope: minigames while they run, arena unlocks, random numbers, enemy AI.

A value lives in one subsystem, the one for the thing it is about. Room has where the player is, and
Level what the place FFX shows is made of, its effects too. An actor is the same in any room and in battle, so actors have
their own subsystem.
- **Script holds the player** is one flag in FFX, set for scenes, talks and chests alike. Player has it, and it doesn't mean
  "cutscene".
- **Wind** is one global value in FFX, but each room's script sets it, so Level has it, with the light and fog.
- **Babbling** is one flag per actor, for the mouth FFX flaps at random as someone speaks. Actor has it. It doesn't tell whose line is
  showing, and a close-up whose animation acts the line may not have it.
- **The player** is to actors what a PlayerController is to its Pawn. Player says which actor is the player's now, and Actor
  has its place, model and the rest.
- **Dialogue choices** are Dialogue's. Menu has every other menu.

These look the same and aren't:
- **Aeons:** Party has each one's stats and joined flag (`PlySave`). Story has the save's separate unlock flags for Anima,
  Yojimbo and the Magus Sisters.
- **HP:** the save (`PlySave.hp`) and the battle (`ChrRam.hp`) each store it. The save's doesn't follow a fight: FFX
  copies it into the battle as one starts and back only as it ends (stage 6). So in a fight Party reads the battle's, as
  Battle does, and both give the same HP. Battle has the monsters' too.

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
`GetActorOf(StandIn)`. That goes for the rows of FFX's tables too: `Item->GetCount()`, `KeyItem->IsOwned()`, and once Story's work
adds it, `Monster->GetCaptureCount()`.

| Class | Found through | Answers, among the rest |
|---|---|---|
| `UFFXPartyMember` | Party, aeons too | HP, MP, stats, abilities, overdrive, whether it is in the frontline; its weapon and armour (Inventory's work), affection and celestial weapon (Story's), sphere grid node (Sphere Grid's), its actors |
| `UFFXStats` | a party member; a monster of FFX's table; a combatant too once Battle's work uses it | strength, defense, magic, magic defense, agility, luck, evasion, accuracy |
| `UFFXOverdrive` | a party member | its name, the overdrives in it, how full the gauge is, whether it is ready, its mode, the modes learned |
| `UFFXGear` | Inventory | name, abilities, slots, power, the party member it is for, whether it is equipped |
| `UFFXItem`, `UFFXKeyItem` | Inventory, the tables | name, description, what using it does; how many the party has, or whether it has it |
| `UFFXCommand`, `UFFXGearAbility`, `UFFXMonster` | the tables, and whatever they belong to | what FFX's table says of it, below |
| `UFFXActor` | Actor | place, model, animation, look, look target, where it is held and what it holds, stand-ins, the party member it is |
| `UFFXActorLook` | an actor | tint and opacity, HSV shift, the colour sweep |
| `UFFXActorAnimation` | an actor | the motion FFX plays, its frame and length, the animation replacing it |
| `UFFXActorPoint` | an actor: what it looks at, where it is held | the actor it is on, which point of its model, where that is |
| `UFFXCombatant` | Battle | HP, statuses, stats; its actor, its party member |
| `UFFXSpellCast`, `UFFXBattleEffect` | Battle | details, whose it is, stand-ins |
| `UFFXLevelEffect` | Level | details, whether it is replaced, stand-ins |
| `UFFXInteractable` | Interaction | what it is, place, in reach or not |
| `UFFXSphereNode` | Sphere Grid | what it holds, place, who activated it, the nodes it links to |

- They are `UObject`s, as Blueprint can't call functions on a struct. They are read only, and only their subsystem makes them.
- **One object for one thing**, for as long as it exists: asking twice gives the same object, so `==` works and a mod can keep it.
  It answers with what is true now, not when it was got. C++ keeps one, or a struct that names one, in a `UPROPERTY`, or Unreal
  may free it.
- **An object never becomes another thing.** When FFX gives an actor's slot to another model, that is a new `UFFXActor`. One that
  can go away has `IsPresent()`. Once gone, what it was stays as last known, such as an actor's model and place. What
  it is doing or linked to ends: it isn't visible, babbling or replaced, its speed is 0, it isn't held, and it has no stand-ins.
- **A point is an object too**, agreed with the user: it always is the same point of the same actor, and works out where that is when
  asked, so it follows the actor. What an actor looks at next is another one. A bare spot is on no actor. A level's effect sits on a
  bone by its number, which mostly is no named point, so it isn't one of these.
- **An actor's look and animation are objects too**, agreed with the user. Each actor has one of each, which follows it, so a mod can
  keep it. `GetAnimation` is null before FFX has played anything. `OnAnimationStarted` gives the actor alone, which is asked for the rest.
- **Stand-ins are asked for by role**, agreed with the user: `GetReplacements` gives what makes up the winning mod's version, which can be
  several Blueprints and all go when another mod wins. `GetAdditions` gives what any mod adds, whoever wins, and `GetStandIns` both.
  FFX's own model lit by UE5 is a replacement too, the one any mod's beats: FFX's drawing of it stops. Weapons
  and armor hang on its hand points as on any stand-in's, so they follow its pose each frame.
  `IsReplaced` isn't the same as having replacements, as a stand-in can hide FFX's and show nothing.
- **A room's effect lasts as long as its level**, also while FFX has it stopped, as it can run again.
- **Things link to things**: `Combatant->GetActor()`, `Battle->GetTurnOrder()` as combatants, `Player->GetActor()`. A link that may
  lead nowhere returns null, such as a monster's party member. There is no empty object in its place, agreed with the user: it would
  hide the mistake.
- **A fact only some of them have** returns a bool beside its value, such as a member's celestial weapon: Seymour and the aeons
  have none, which isn't the same as one not found yet. It is no error to ask.
- **An event about one actor is that actor's**, asked for by the user: `Actor->OnSwimStarted`, so a stand-in hears its own actor alone.
  The actor subsystem's are about the set: an actor appeared or left. Whether Battle's events work this way is not decided.
- **Events hand over the same objects**, so a hit names its combatants, not their numbers. `FFFXEffectContext`, which
  effect stand-ins read, does too: Battle's stage changes its characters, and the actor stage its level effect,
  which answers with the actor it is bound to, as that one may be no combatant.
- **A combatant's body is its actor's**: place, model points, size and height are asked of `Combatant->GetActor()`. Battle has
  only what a fight adds, such as its home position.
- **The object is as thin as the subsystem.** What it answers may come from another area, whose code still works it out.
- **Mods depend on behaviour, not data**, asked for by the user: everything is asked of an object, one thing at a time, also what never
  changes, such as a command's name. A struct ties mods to how the bridge keeps a thing, and a copy of it goes out of date. Numbers,
  text and enums are plain values, and an event may give those of its moment, such as how many of an item there were before.
  Level's lighting, wind and ground and Room's exits are still structs, and Battle's hits are its own work's to settle.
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
| Commands | name, description, category, cost, power, element | |
| Items | name, description, effects | price |
| Key items | name, description | |
| Gear abilities | name, description, effects | price |
| Monsters | name, base stats | |
| Characters | name | |

### Lookups

For what no subsystem is showing: a bestiary, or a mod that names an item itself.

| Object | One by id | All of them |
|---|---|---|
| `UFFXCommand` | `Get FFX Command` | `Get All FFX Commands` |
| `UFFXItem` | `Get FFX Item` | `Get All FFX Items` |
| `UFFXKeyItem` | `Get FFX Key Item` | `Get All FFX Key Items` |
| `UFFXGearAbility` | `Get FFX Gear Ability` | `Get All FFX Gear Abilities` |
| `UFFXMonster` | `Get FFX Monster` | `Get All FFX Monsters` |

- The subsystems hand out the same objects: the command in "Yuna cast Fire" is the `UFFXCommand` that `Get FFX Command` returns. Each is made
  as it is first asked for (`TFFXTableObjects`) and lasts as long as the world.
- There is one for each row, had or not, so an item the party has none of answers 0.
- One by id returns none when FFX has no such id.
- Characters have no lookup, as each is Party's `GetMember(Id)`. The table is where the members' names come from.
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
| 8 | ActorAnimation, LevelEffects |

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
| `ffx.player` | whether a script holds the player; stage 8 added the rest |
| `ffx.tables.commands`, `.items`, `.key-items`, `.gear-abilities`, `.monsters`, `.characters` | FFX's tables |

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

Only for what a stand-in reacts to, not for every event: hit, turn started, HP changed and defeated on Battle.
The filter is written once, and every subsystem uses it.

A hit carries its own elements, as the command's miss the ones a weapon adds, and there can be several. Not yet found in FFX:
look for them beside the damage in the hit hook.

Done when the subsystem matches the harness in the same update through a whole battle, and every hit fires, also several in
one update and from poison, regen and counters. Hits come from a hook, as comparing HP would merge two in one update. Today's
hook keeps only the effects and spells it follows, so it has to widen.

`battle_state` is 0 with no battle, 4 to 9 and then 0x22 from when one is queued until its level is in (`FfxBattle`), 1 fighting,
then 2 and 25-31 while ending, then 0 (`ffx-battle-state.md`). The results screen comes after that, so results is a state of its
own.

### 5. add a guide and example mod for the channel API

A guide and an example mod with code in both games, using only what is public. Done when it works from the released
download in both directions, and the log says which half is missing when one is. Check whether a struct made in Blueprint
matches by its shown names in a packaged game.

### 6. add party and inventory subsystems

Built 2026-12-28, in `ffx/src/GameState/Party` and `Inventory` and FFXBridge's `GameState` folders. Fahrenheit maps the save
data. Done when both subsystems are right after a battle, a shop, a chest and a loaded save.

Settled with the user:
- **A member is asked by a function for each thing**, `Member->GetHp()`, not handed over as one struct: the API is asked for what
  someone can do or how they are, not for their data.
- **In a battle Party gives what is true there now**, not what the save still holds. The user is fine with this but has no
  strong wish for it.
- **An event about one member is that member's**, `Member->OnHealthChanged`. Party keeps those about the group: `OnJoined`, `OnLeft`
  and `OnFormationChanged`. Each still gives its member, so one handler can serve several.
- **Stats and overdrive are objects of their own**, `Member->GetStats()->GetStrength()` and `Member->GetOverdrive()->GetGauge()`, each one for as
  long as the member. HP, MP and their maximums stay the member's: they are what someone has left, not what they are capable of, and a
  health bar needs both. So `OnHealthChanged` tells of the maximums too, and `OnStatsChanged` doesn't.
- **An actor tells which member it is**, `Actor->GetPartyMember()`, null for anyone else, and a member gives all of its actors,
  `Member->GetActors()`. FFX can have several for one member, and which one is meant depends on what a mod is doing.
- **A piece of gear tells who it is for**, `Gear->GetPartyMember()`, whoever has it on and also once it is gone. Fahrenheit calls it the
  owner, which sounds like having it. Outside Party a call says `PartyMember` in full, as a bare member doesn't say of what.
- **Names are FFX's own words first, then Fahrenheit's**, unless Fahrenheit's would mislead. Gear abilities are what FFX's results
  screen calls Equipment Abilities. Sphere levels are the ones left to spend, as FFX speaks of them. A call that answers yes or no
  starts with `Is` or `Has`.
- **FFX's menus guide how things are modelled.** `Member->GetAbilities()` is what its menus list of what someone has learned, the
  overdrives and the aeons' special attacks included, and `Command->GetCategory()` says which list. Attack, Item and the buttons that
  open a menu are no abilities, and their category is `None`. What a fighter can choose in a battle, those included, is Battle's to tell.
- **An overdrive is a thing with many commands**, as on FFX's Overdrive screen: `Member->GetOverdrive()->GetName()` is Bushido and its
  `GetCommands()` Dragon Fang and the rest, which are abilities too. Yuna's has none, and an aeon's has no name.

Chosen while building, not by the user, so open to change:
- To hear of everyone in the party, a mod binds to `GetMembers`, then in `OnJoined`, and unbinds in `OnLeft`. Loading a save or
  starting a new game raises neither, so it starts over in `OnGameLoaded` and `OnNewGameStarted`. What is only shown for a moment,
  such as a menu, needs none of it: it asks as it opens.
- `OnEquipped` and `OnUnequipped` are the member's too, not Inventory's. They give the piece beside the member.
- HP and MP have an event of their own, `OnHealthChanged`, so that a handler of `OnStatsChanged` doesn't run on every hit.
- There is a `UFFXPartyMember` for each of FFX's 18, in the party or not, and it stays the same through loaded saves. So it has
  `IsInParty()` and no `IsPresent()`. `GetMember` is null for any other number, such as a monster's.
- A piece of gear is a new `UFFXGear` for each save loaded, also when the same save is loaded again. Once gone, it keeps what it
  was, who it is for too, and is no longer equipped.
- c901 to c922 count as whoever's close-up they are numbered after, so c905 is Wakka. FFX has the files, but none was seen in the game.
- Whether the party has a key item is the key item's to say, `KeyItem->IsOwned()`, as how many of an item is the item's.
- Key items are a table with lookups like the others. FFX numbers them from 0xA000, the Al Bhed primers among them.

Whether the save's HP follows a fight: **only its end.**
- `FUN_0079b4f0` fills each fighter from the save as a battle starts. `FUN_00785fc0` copies them back in the update the battle
  ends, just before the fighters are freed. In between the fight's damage and healing never reach the save; a change of gear
  only cuts its HP and MP to a lower maximum. The results screen comes after the copy.
- Copied back with them: the frontline and backline, and the overdrive gauge and mode. Someone knocked out is saved with 1 HP.
- Written to the save at once, in a fight too: items, gil, gear and who wears it, abilities learned, enemies defeated. A change of gear
  also works out the save's stats anew.
- FFX's own `FUN_00787230` answers from the battle while there is one and else from the save, for HP, MP and stats.
  `PartySource` does the same, from when the battle's level is in (`FfxBattle.HasFighters`).
- As it copies them back, `FUN_007860f0` works out the aeons' stats anew from Yuna's and the number of battles, so their stats
  can change after any fight. `OnStatsChanged` tells of it.
- A fighter's HP and MP are `ChrRam.hp` and `mp`, which a hit, a heal or a spell's cost changes as it lands. `current_hp` and `current_mp` are
  a copy FFX works out each hit on beforehand (`FUN_00789740`), which runs ahead, can go over the maximum and misses what a caster spends.
- While Yuna has an aeon out, that aeon alone is the frontline, and Yuna is in neither line.
- The battle's line-up is at `Btl` + 0x1FC5 (frontline) and + 0x1FD3 (backline), one byte for each character's id, 0xFF for none.

| Channel | Is |
|---|---|
| `ffx.party` | the frontline and backline, and for each of the 18 whether they are in the party, HP, MP, stats, overdrive gauge and mode, AP, the AP the next sphere level takes, sphere levels and enemies defeated |
| `ffx.party.abilities` | the abilities and overdrive modes each has learned |
| `ffx.party.models` | the models each of the 18 can have, which is how an actor's member is told (`MemberModels.cs`) |
| `ffx.inventory` | gil, items with their counts, key items |
| `ffx.inventory.gear` | every weapon and piece of armour, with its name, abilities, who it is for and who wears it |

- How many actors a member has, seen 2026-12-31: one in a room, in a battle and in two scenes on Lake Macalania, where a close-up's
  model takes the usual one's place. As the Magus Sisters are summoned each has two, shown in turn or not at all, and Anima up to
  four, several shown at once. Which of them fights is the battle's to say, `Combatant->GetActor()`.
- FFX keeps what is learned of the overdrives and the aeons' own moves in one map for everyone. What its menus list, whose it is and
  in what order comes from the kernel's `st_number`, which the Abilities, Overdrive, Status and Aeons screens and the Sphere Grid
  read (`AbilityTable.cs`). A command's own row says only where it goes in the battle menu, where an aeon's are all on the main one.
- Seymour's overdrive is named Attack there, and Yojimbo has Wakizashi twice, of which the status screen shows one.
- FFX looks for items in the first 112 places of the save's 256 only.
- A piece of gear keeps its slot in FFX's list for as long as the party has it: a new one takes the first free slot
  (`FUN_007ab910`) and nothing sorts them. So obtained, lost, customized and worn are told by comparing slots, and `UFFXGearList` keeps a
  slot's object only while it holds the same piece.
- On the results screen FFX counts gil up by one an update, so `OnGilChanged` fires for each step. AP counts up too, so
  `OnSphereLevelGained` fires as each level is reached.

### 7. add a story subsystem

Story progress and script variables by FFX's ids, plus any save byte by its offset, for flags nobody has named. Done when
they match the harness across a story scene and a loaded save.

### 8. add actor, player and camera subsystems

Built 2026-12-28, with the ActorAnimation and LevelEffects channels on the channel API and their old layouts gone.

| What was `UFFXActorHub` | Is |
|---|---|
| FFX's actors and what stands in for each | `UFFXActorSubsystem` |
| spawning and retiring their stand-ins | `UFFXActorStandInSpawner`, which tells the subsystem |
| their clips, skeletons and poses | `UFFXActorPoses` |

Each actor is a `UFFXActor`, which answers for itself. `FFFXActorRoster` makes one as a slot of FFX's actor array gets another
model, keeps it to FFX's latest update, and lets it go with the last it knew.

`UFFXLevelEffectHub` split the same way: `UFFXLevelSubsystem` serves the room's effects, each a `UFFXLevelEffect` for as long as
its level is in, and `UFFXLevelEffectStandInSpawner` spawns at those a stand-in lists. `FFFXEffectContext::LevelEffect` is that
object, and a level effect has no `DrawnOn`: its stand-ins ask it for the actor it is bound to.

`UFFXCameraSubsystem` owns FFX's camera: `UFFXBridgeComponent` gives it the camera of each frame it puts on screen, and moves UE5's
camera to its answer. What draws FFX's picture asks it too, for the depth mapping. The user would have photo mode's camera for FFX
written through it as well.

`UFFXEffectRegistry` links effects and their stand-ins for every family. The two spell and battle effect hubs are stage 4's.

| Channel | Is |
|---|---|
| `ffx.actors` | every slot of FFX's actor array: model, place, look, speed, swimming, look target |
| `ffx.actors.animation` | the clip FFX shows on each, its frame, and whether its mouth moves |
| `ffx.level.effects` | every fp entry of the room: run state, matrix, the actor and bone it is on and that bone's matrix |
| `ffx.player` | whether a script holds the player or a battle is on, their actor's slot |

Found in FFX:
- **Fades.** The draw filter `FUN_0082c0c0` lays colours over the picture from five 16-byte slots at `0x1300708`, on while their
  bit is set in the mask at `0x1300704`. A slot's kind says which way it goes, and whether it adds its colour or mixes it in.
  Other full-screen quads (`FUN_00812fa0`, `FUN_00924c70`) are drawn elsewhere and aren't in it.
  FFX skips the filter for one update as it loads, which isn't a fade, and for as long as the battle results are up, when nothing
  covers the picture though a slot still says so.
- **Speed.** `FUN_00832e10` walks an actor `chr_speed * 0.05` field units each update, checked against how far they went, for the
  player and villagers. Hidden actors walk on only when `actor+0x181` says so, and otherwise keep a speed that means nothing.
- **Battle swirl.** Byte 5 of the `BrokenScreenEffect` object, whose pointer is at `0x8DEC98` (RVA), says it shows.
- **Swimming** is motion type 2 at `actor+0x186`, which a room's script sets (`FUN_00a78ec0`). `FUN_00832e10` then moves the actor by
  `FUN_00835d30`, with its swimming motions, and no floor shadow is drawn. Type 3 has no floor shadow either, and what it is isn't
  known. In battle the type comes from the fighter's own data (`FUN_00796f70`): in Besaid's lagoon nobody has 2, the piranhas included.
  Tidus, Wakka and Rikku weren't in that battle.
  The field's scripts give 2 to characters mostly (call `0x5013`), and never to a save sphere, though its model has a swimming motion.
- **The player's actor** is `DAT_01300788`, and `actor+0x824` the ground triangle FFX has it on, or -1.
  FFX has none in a battle or while a script holds the player, and neither has Player, agreed with the user.
- **What an actor looks at**: `ffx-character-animation.md`.

Checked 2026-12-28 in Besaid and Guadosalam, with stand-ins on the party, creatures, villagers, chests and weapons: every one
where FFX has its actor in the same update, over 779 frames. Three room effects' stand-ins were on their effects too. Frame time against main, in UE5 with the dressed party:
village 10.2 ms on both, battle 11.7 and 12.2 on main.

Left out:
- Events as a stand-in appears or goes, decided with the user. A stand-in has its own `BeginPlay` and `EndPlay`, and nothing listened.
- Fades and the battle swirl, decided with the user. The mirror draws both, and replacing them isn't supported. If a mod comes to need
  fades, they go on Camera, read from the frame layers (`ffx-frame-layers.md`), which have what FFX drew.
- Which character the player is, and the ground under them, decided with the user. Which party member an
  actor is, `Actor->GetPartyMember()` tells, the player's too. Footsteps and dust belong to a
  stand-in, whoever walks, and Level tells the ground at any spot.

Picked while building, and not settled with the user:
- `OnAnimationStarted` fires once for each motion FFX starts, not for each clip a motion is played as. FFX starts
  a fighter's idle anew each time it ends, and each fires.
- An actor that is swimming or babbling as it appears fires no event for it, so a splash doesn't play as a room opens with the player in water.
- A battle in the middle of a scene fires neither of Player's events, though no script holds the player in it.
- An actor that is gone also keeps its last look and animation.
- FFX has another actor array in each room, so a room's actors are new ones, also where slot and model match (`ActorArrayHook.cs`).
- UE5 works out a model point itself, from the points in the model's skeleton and the pose UE5 gives a model it lights, so it is right on
  that model's bone. On a model FFX draws itself it is off by some centimetres where FFX moves a bone outside the clips, such as
  part of a Water Flan's body, and for the few updates a run blends in or out.
- `GetModelPoint` is at the point of the stand-in that replaces the actor, where that has one. Where FFX's model lacks the point, it
  is at the model's origin, as for FFX's own effects.
- An actor walking into a wall has the speed it walks at, not how far it gets.
- An actor appears when FFX has it, whether or not FFX draws it. `IsVisible` says that.
- An actor stays the same one while its stand-ins change.
- A head turned by angles alone looks at nothing.

### 9. add dialogue, cutscene and menu subsystems

Only what is mapped. Done when each line, choice, scene and menu fires once, through a story scene and the pause menu.

### 10. add interaction and sphere grid subsystems, and what else ffx still hides

Reverse engineering first. Both subsystems wait on it, as the table shows. The rest goes into the subsystems that exist by
then: base prices, who is speaking, scene or short talk, shot cuts, other submenus. Music and sound effects get a subsystem
if FFX's start of each track is found. Note here whatever isn't found, with what was tried.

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
