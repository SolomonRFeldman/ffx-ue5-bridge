# FFX battle state

How FFX holds a battle's state, for the game harness's `battle` snapshot and the viewer's battle panel.
Addresses are VAs in FFX.exe (image base 0x400000); Fahrenheit's `Globals` take RVAs.

## Characters
- One array of 0x1F `Chr` (0xF90 bytes each) at `Globals.Battle.player_characters`. Slots 0x00-0x11 are the party
  and aeons, 0x14-0x1B the encounter's monsters in its list's order (`EncounterReader.FirstMonsterChr`).
- In the fight: `in_battle` (+0xDC8). A monster killed leaves it (`stat_death` (+0xDCC) 2, `ram.status_suffer`
  DEATH, HP 0) but keeps `in_hp_list` (+0xDD8), which unused monster slots don't have; every party member and aeon
  has `in_hp_list`, fighting or not. `stat_exist_flag` (+0xDD2) is set in every slot, used or not (2026-11-24).
- Name: `ram.name` (+0x540), FFX-encoded, the name FFX shows (a renamed Tidus included); monsters' too
  (2026-11-24).
- HP and MP: `ram.current_hp` / `ram.max_hp`, `ram.current_mp` / `ram.max_mp`.
- Statuses: `ram.status_suffer` (permanent: KO, Zombie, Petrify, Poison, the Breaks, Confuse, Berserk, Provoke,
  Threaten), `ram.status_suffer_turns_left` (timed, a turn count each: Sleep, Silence, Darkness, Shell, Protect,
  Reflect, the NulX, Regen, Haste, Slow), `ram.status_suffer_extra` (Scan, the Distills, Shield, Boost, Eject,
  Auto-Life, Curse, Defend, Guard, Sentinel, Doom).
- Position: `actor`, the FFX actor the mod already places (`ActorPlacementReader`).

## Whose turn
- The command list waiting on input is the top of FFX's battle window stack (`BattleCommandWindow`); its
  `cur_chr_id` (+0x08) is the character it's for. Verified for the party (2026-11-24).

## Switching party members
- L1 on a character's command list (`FUN_0089c900`, `FUN_0089cde0`) opens window type 0xA (input
  `FUN_008a2160`) unless `FUN_00784ff0`'s per-character flag blocks it. It ignores the pad for 0.3 s, then Up / Down
  move, wrapping, Cross confirms and Circle backs out.
- The list (`FUN_00785410` case 10): reserves in order from `DAT_0112c8a3`, their count in `DAT_0134080c`, the cursor
  at window +0x42. A KO'd reserve is refused (`FUN_0079a080`).
- Cross queues command 0x3002 (`FUN_007ae370`); `FUN_007adae0` gives the newcomer the formation slot in
  `DAT_0112c895` and the one leaving the reserve's place in `DAT_0112c8a3`.

## Turn order
- `Btl.ctb_list` (Btl+0x130, VA 0x0112AA00): 32 entries of u8 chr and u16 ctb, unused entries chr 0xFF.
  `FUN_0079a200` rebuilds it: entry 0 is the character acting now (`DAT_0112bdf0` while `DAT_0112c9e6`), the rest
  FFX's prediction of the turns after it, stepping every eligible character's `ram.ctb` (+0x65C) forward. Eligible:
  `in_battle`, `in_ctb_list` (+0xDD7), not `stat_death`, not Petrified (`ram.status_suffer` bit 2, +0x606).
  This is the list FFX draws on screen, so the harness reads it rather than predicting.

## Target picking
- `FUN_0089a860` pushes it in place of a command list: window +0x02 = 1, +0x42 the cursor, +0xD8 from
  `DAT_0133d178`, the selection mask in the targeting block at 0x0133D0D0 (`FUN_0089abd0` clears and seeds it).
- +0xD8 is one u32 with a bit per chr (bit 0x14 the first monster), whose low and high halves Fahrenheit names `sel_chrs` / `sel_mons`,
  and follows the cursor as it moves (2026-11-24).
- The window stays at state 4 after the pick is confirmed, until the action plays out; `DAT_023cc08c`, a bit per
  character given a turn, clears on the confirm (`FUN_008975a0`) (2026-11-25).
- `FUN_0089d390` is its input: one list of masks per side, party `DAT_0133d180` (count `DAT_0133d17c`) in formation order,
  enemies `DAT_0133d1d4` (count `DAT_0133d1d0`) in slot order, built by `FUN_00898640` from those targetable
  (`Chr.stat_cursor`, not dead). Index `DAT_0133d1fc`, side `DAT_0133d200` (1 the enemies), `DAT_0133d1fe` 1 when the
  command reaches both sides; a group command has one entry per side. Lists wrap. Switching sides goes to the nearest by
  angle and distance (`FUN_008990f0`).
- `DAT_0112c9cd`, set by battle script (`FUN_007a7340`), picks what the D-pad means, previous / next / switch side:
  0 Up / Down / Left or Right, 1 Down / Up / Left or Right, 2 Right / Left / Up or Down, 3 Left / Right / Up or Down.
  24 presses in layouts 0 and 1 matched (2026-11-25).

## After a battle
- `in_battle` goes false some 160 ticks after `battle_state` leaves 1 (2, 25-31, then 0), and the field has no player while
  FFX shows its results screen: Tk menu 0x11 (`PTR_FUN_00c59524`; init `FUN_008bdb70`, control `FUN_008ba660`, draw
  `FUN_008bb7a0`). Open while bit 0x11 of `DAT_018408ec` is set; the menu's own active byte stays set afterwards
  (2026-11-25).
- `DAT_01869f08` is its step, 0 to 43. Waiting on Cross: 14 the AP page, 19 its stand-in when nobody earned AP, 26 the
  gil and items page. 12 and 24 count AP and gil up, and Cross skips the count. 32-41 is the list for dropping gear
  from a full inventory, 35 and 41 notices any button closes. A fight's path, seen live: 10, 11, 13, 14, Cross, 15,
  20-24, 26, Cross, 27, 6, 8 (2026-11-25).
- What it shows: `Globals.Battle.reward_data` (`DAT_02310ea0`). The step-12 count empties `get_ap_temp`, and the
  screen's end clears the rest.
