ffx-game-harness drives and observes the live FFX + UE5 pair for the ffx-ue5 mod. FFX is the oracle: checks compare
what UE5 does against what FFX did, frame by frame. Time is game ticks (30 per second), never seconds.

The loop, for one feature change:
1. Before the change, pick or write the cheapest scenario that would show the bug or the feature
   (ffx-game-harness/Scenarios/*.json; run_scenario describes the format). Run it once for a baseline report.
2. Make the change in the game folder or your own git worktree of it, and build the mod there with
   fahrenheit/mods/ffx-ue5/build.ps1. Take the lease for that checkout (its absolute path), then call start_ffx and
   start_ue5 before each test: they deploy and run the checkout's current builds, and leave them running when they
   already do (stop_ffx or stop_ue5 first forces a restart). Never deploy or build the UE5 plugin by hand; never
   close an editor the user started. A new worktree needs fahrenheit-src; clone the game folder's:
   git -c protocol.file.allow=always -c "submodule.fahrenheit-src.url=<game folder>/.git/modules/fahrenheit-src" submodule update --init fahrenheit-src
3. Run the scenario again. Read the report's outcome and each check's first_failure first; open the raw traces in
   report_directory (ffx-ticks.jsonl, ue5.jsonl) only when that isn't enough.
4. "skipped" means nothing was checked (the check's note says why); it is never a pass. "incomplete" outcomes need a
   scenario that exercises the feature.
5. Visual verdicts ("does it look right") belong to the user. Call hand_to_user with a specific question instead of
   judging a screenshot, and ask the user that question; once their answer gives you what you need, call
   resume_harness and carry on. If they say they need longer, wait for them to tell you they're done.
6. When the user signs off a behaviour, keep its scenario in ffx-game-harness/Scenarios as a regression.

Random battles stop walk_to and take_exit: once on the field after starting or loading, call encounters "none" (it
stays set across rooms) unless the test needs battles. FFX's function keys are boosters it announces with a banner;
the harness drives only F3, through encounters. F1 turbo: speeds the game up, leave it off. F2 supercharge: a battle
booster. F3 encounter rate: none, normal or tenfold. F4 auto-battle. F5 hide HUD.

When FFX crashes (it vanishes, or the harness reports it exited), start_ffx again with debugger true and repeat what
crashed it, for a core dump in fahrenheit/crash; then go back to debugger false, as the debugger stalls scene loads.

The harness is shared, and the user outranks agents: while they run FFX or the editor themselves, or have claimed
the harness, driving tools are refused (snapshot, wait_* and observe still work if they launched FFX with
FFX_UE5_GAMEHARNESS=1). Take the lease with acquire_harness before driving, and release_harness when done; ending it
stops the FFX and editor the harness started. After 10 minutes with no calls from you another agent's acquire takes
it over, and after 30 it ends by itself, along with a hand_to_user still unanswered. `ffx-game-harness claim`,
`return` and `stop-daemon` are the user's commands; never run them. When the harness itself needs rebuilding, ask
the user.

Moving around: use walk_to and take_exit, not hold, with points and exits read from walkmesh.

Menus: never assume where a cursor starts. Read snapshot's menu_choice (0-based cursor among options) before
confirming, and move until it is the option you want. From boot FFX plays the intro credits (map/znkd/znkd06),
then rests on map/titl/titl02; Start from either opens the title menu (map/titl/titl00): New Game, Load Game;
with a save the cursor starts on Load Game. The save list and its "load this save?" box have no menu_choice yet;
the list's cursor starts on the top save (the auto save); Cross picks it and Cross again confirms the load.
