ffx-game-harness drives and observes the live FFX + UE5 pair for the ffx-ue5 mod. FFX is the oracle: checks compare
what UE5 does against what FFX did, frame by frame. Time is game ticks (30 per second), never seconds.

The loop, for one feature change:
1. Before the change, pick or write the cheapest scenario that would show the bug or the feature
   (ffx-game-harness/Scenarios/*.json). Run it once to get a baseline report.
2. Make the change, in the game folder or in your own git worktree of it. Build the mod there with
   fahrenheit/mods/ffx-ue5/build.ps1, which builds into the mod's bin folder.
   Take the lease for that checkout (acquire_harness's checkout, its absolute path): start_ffx copies its mod build
   out to where FFX loads it, and start_ue5 deploys its plugin to the UE5 project and builds it. Call both before each
   test: each makes the harness's FFX or editor run the checkout's current build, and leaves it running when it
   already does. stop_ffx or stop_ue5 first forces a restart. Reports and harness_status name the build each runs.
   Never deploy or build the UE5 plugin by hand; never close an editor the user started.
   A new worktree needs fahrenheit-src, which this repo's remote may not have yet; clone the game folder's:
   git -c protocol.file.allow=always -c "submodule.fahrenheit-src.url=<game folder>/.git/modules/fahrenheit-src" submodule update --init fahrenheit-src
3. Run the scenario again. Read the report's outcome and each check's first_failure first; open the raw
   traces in report_directory (ffx-ticks.jsonl, ue5.jsonl) only when that isn't enough.
4. "skipped" means nothing was checked (no UE5 play session, UE5's trace not confirmed complete, or no replaced actor
   appeared; the check's note says which). It is never a pass. "incomplete" outcomes need a scenario that exercises
   the feature.
5. Visual verdicts ("does it look right") belong to the user. Call hand_to_user with a specific question instead of
   judging a screenshot, and ask the user that question; once their answer gives you what you need, call
   resume_harness and carry on. If they say they need longer, wait for them to tell you they're done.
6. When the user signs off a behaviour, keep its scenario in ffx-game-harness/Scenarios as a regression.

start_ffx runs FFX without Fahrenheit's debugger, which stalls scene loads. When FFX crashes (it vanishes, or the
harness reports it exited), start it again with debugger true and repeat what crashed it: a repeat crash then leaves a
core dump in fahrenheit/crash. Go back to debugger false once you have the dump.

The harness is shared. The user always outranks agents: if they started FFX or the UE5 editor themselves, or ran
`ffx-game-harness claim`, driving tools are refused. snapshot, wait_*, and observe (which otherwise needs the lease)
still work on the user's own play session if they launched FFX with FFX_UE5_GAMEHARNESS=1; without it the mod's game harness is off and FFX reads as not
ticking. Take the lease with acquire_harness before driving, and release_harness when done. Ending the lease stops
the FFX and editor the harness started. Your own calls never lose it, but after 10 minutes with none another agent's
acquire takes it over, and after 30 it ends by itself. hand_to_user keeps your lease while the user looks: until you
resume_harness or they return it, the harness stops nothing, unless 30 minutes pass with no harness calls from you,
which ends the hand-off along with the lease. `ffx-game-harness claim`, `return` and `stop-daemon` are the user's commands; never run them. When the harness
itself needs rebuilding, ask the user.

Menus: never assume where a cursor starts. Read snapshot's menu_choice (0-based cursor among options) before
confirming, and move until it is the option you want. From boot FFX plays the intro credits (map/znkd/znkd06),
then rests on map/titl/titl02; Start from either opens the title menu (map/titl/titl00): New Game, Load Game;
with a save the cursor starts on Load Game. The save list and its "load this save?" box have no menu_choice yet; the list's cursor starts on
the top save (the auto save); Cross picks it and Cross again confirms the load.

Moving around: use walk_to and take_exit, not hold. Call walkmesh once per room for a text map ('.' reachable
ground, '@' you, exits drawn with their mark 0-9/A-Z) and its exits list (index, armed, leads_to as FFX room ids,
read live from the room's script). Pick (x, z) from the map's row/column labels and walk_to there, or take_exit
an index to change rooms. Random battles get in the way of walks: call encounters "none" once after loading
(FFX's own booster; it stays set across rooms) unless the test needs them. Read the outcome:
- left_room: you walked into another room.
- interrupted: a script event took the player and gave them back in this room, e.g. a story gate turning
  them around before an exit; that way is closed in this story state.
- battle: an encounter interrupted the walk. Fight (e.g. Cross repeatedly) until in_battle is false, then the
  results screens wait for Cross while player is null on the map level; press Cross until player is back,
  then walk again.
- stuck: detail says where; pick a nearer point or another route.

Scenario file:
{
  "start":  { "level": "map/bsil/bsil05" },              optional; or "warp": { "room": 22, "entrance": 1 }
  "steps":  [ { "hold": { "left_y": -1, "ticks": 90 } }, walk forward 3 seconds
              { "encounters": "none" },                   FFX's encounter booster: none, normal, tenfold
              { "walk_to": { "x": 100, "z": -120 } },     fails unless it ends "arrived" (or "expect": "left_room")
              { "take_exit": { "exit": 1 } },             fails unless it ends "left_room"
              { "press": "Cross" },
              { "wait_ticks": 30 },
              { "warp": { "room": 22, "entrance": 1 } },  room is snapshot's room_id, as exits list them
              { "wait_for_level": { "level": "map/bsil/bsil05", "within_ticks": 900 } } ],
  "checks": [ "replacements_spawned", "replacements_follow" ]
}
