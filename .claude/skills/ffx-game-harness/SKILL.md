---
name: ffx-game-harness
description: The procedure for testing ffx-ue5 and FFXBridge changes on the live FFX + UE5 pair through the ffx-game-harness MCP tools (acquire_harness, start_ffx, start_ue5, run_scenario, walk_to, capture, recording...), and the rules for sharing the harness with the user and other agents. Load it before the first harness call of a session.
---

# ffx-game-harness

The harness drives and observes the live FFX + UE5 pair for the ffx-ue5 mod. FFX is the oracle: checks compare what
UE5 does against what FFX did, frame by frame. Time is game ticks (30 per second), never seconds.

## The loop, for one feature change
1. Before the change, pick or write the cheapest scenario that would show the bug or the feature
   (`ffx-game-harness/Scenarios/*.json`; run_scenario describes the format). Run it once for a baseline report.
2. Make the change in the game folder or your own git worktree of it, and build the mod there with
   `fahrenheit/mods/ffx-ue5/build.ps1`. Take the lease for that checkout (its absolute path), then call start_ffx and
   start_ue5 before each test: they deploy and run the checkout's current builds, and leave them running when they
   already do (stop_ffx or stop_ue5 first forces a restart). Never deploy or build the UE5 plugin by hand; never close
   an editor the user started. A new worktree needs fahrenheit-src; clone the game folder's:
   `git -c protocol.file.allow=always -c "submodule.fahrenheit-src.url=<game folder>/.git/modules/fahrenheit-src" submodule update --init fahrenheit-src`
3. Run the scenario again. Read the report's outcome and each check's first_failure first; open the raw traces in
   report_directory (ffx-ticks.jsonl, ue5.jsonl) only when that isn't enough.
4. "skipped" means nothing was checked (the check's note says why); it is never a pass. "incomplete" outcomes need a
   scenario that exercises the feature.
5. Visual verdicts ("does it look right") belong to the user. Call hand_to_user with a specific question instead of
   judging a screenshot, and ask the user that question; once their answer gives you what you need, call
   resume_harness and carry on. If they say they need longer, wait for them to tell you they're done.
6. When the user signs off a behaviour, keep its scenario in `ffx-game-harness/Scenarios` as a regression.

## One call at a time
The harness acts on the live game, so order matters. Send each harness call on its own and wait for its result before
the next; never put two in one parallel block. To record a moment, give start_recording seconds, drive the moment,
then collect the clips with wait_for_recording, which waits for the recording to end; stop_recording stops it at once.
Calls that drive FFX are refused while another runs. In the main conversation a call still
running after two minutes (start_ue5, wait_for_harness, a long scenario) moves to the background: keep working, but
make no driving call until its result is in.

## Getting around
Random battles stop walk_to and take_exit: once on the field after starting or loading, call encounters "none" (it
stays set across rooms) unless the test needs battles. FFX's function keys are boosters it announces with a banner;
the harness drives only F3, through encounters. F1 turbo: speeds the game up, leave it off. F2 supercharge: a battle
booster. F3 encounter rate: none, normal or tenfold. F4 auto-battle. F5 hide HUD.

Moving around: use walk_to and take_exit, not hold, with points and exits read from walkmesh.

Menus: never assume where a cursor starts. Use pick_menu with the option's label, from snapshot's menu_choice. A
fresh FFX holds at its first frame until UE5 plays or a call needs it running (start_ffx's held_at_boot), so start it
while the editor compiles. Released, it plays the intro credits (map/znkd/znkd06), then rests on map/titl/titl02;
Start from either opens the title menu (map/titl/titl00). The save list's top row is the auto save. Menus with no reader, such as pause submenus, shops
and battle's equipment screen, have no menu_choice though they wait on the player.

Battles: choose a command with pick_menu and its target with pick_target, never with the D-pad, whose directions change
from battle to battle. Cross confirms, Circle goes back and Triangle passes a turn (pass_turn). switch_member
brings a reserve in. When the battle is over, call close_results rather than pressing Cross yourself: it presses only
when the results screen waits.

## Getting anywhere
Don't walk or play to a scene, and skip the title menus: load_save puts FFX on the field of a save from any state.
room_state lists the script save variables a room's event scripts read, with the values they compare them against;
set_state those (story_progress and flags), then warp, and the room loads in that state. start_battle starts any
encounter by Fahrenheit's BtlId name (e.g. kino03_10) from the field. battle_debug full_commands teaches every
party member every ability, for casting any spell; toggles like all_invincible keep a test battle going. State edits
never reach the auto save: it is copied aside first and put back when FFX exits.

## Crashes
When FFX crashes (it vanishes, or the harness reports it exited), start_ffx again with debugger true and repeat what
crashed it, for a core dump in `fahrenheit/crash`; then go back to debugger false, as the debugger stalls scene loads.

## Sharing the harness
The harness is shared, and the user outranks agents: while they run FFX or the editor themselves, or have claimed the
harness, driving tools are refused (snapshot, wait_* and observe still work if they launched FFX with
FFX_UE5_GAMEHARNESS=1). Take the lease with acquire_harness before driving, and release_harness when done; ending it
stops the FFX and editor the harness started. When it's busy, wait_for_harness puts you in line: agents get the lease
in the order they started waiting. A wait that times out keeps your place for 2 minutes, so call it again at once: a
lease freed while you aren't waiting goes to the next agent who is. A harness build restarting the daemon empties the
line; running waits resend themselves and line up afresh. While you hold the lease and others wait, each harness result ends with a "Harness queue" notice: finish the test
you are in, then release once you have what you need from live runs rather than keep the lease for later. After 10 minutes with no calls from you the
first agent in line takes it over, and after 30 it ends by itself, along with a hand_to_user still unanswered. `ffx-game-harness claim`, `return`
and `stop-daemon` are the user's commands; never run them.

## Changing the harness
The harness's own code is `ffx-game-harness/`; AGENTS.md (Build ffx-game-harness) says how a change reaches the
running daemon and open sessions, and how to try one first in a worktree.
