# Effect discovery: design (proposal, 2026-11-11)

How a modder finds the FFX effect they want to replace. Setting a rule already works (the FFX Effects tab's
stand-in menu, [ffx-effect-replacement.md](ffx-effect-replacement.md)); finding the row is the hard part.

## Problem

Two tasks the tab can't do today without reading the design doc:

- **The save sphere glow.** It is one of the top three rows of Level effects › "In 5 or more rooms",
  labelled "sprite field" (87 rooms), "mesh + sprites" (85) and "mesh + sprites + light" (82). Nothing says
  "save sphere", or which of the three is the glow.
- **The Besaid waterfall.** You need to know the room is `bsil05`. It has 16 rows, all labelled by
  kind. The falls are three sheet definitions (entries 0, 4 and 16) plus mist sprite fields. Nothing says
  which row is which, and entry numbers and hashes mean nothing to a modder.

Battle effects have the same problem at a smaller scale ("effNo 3 (hit)" under a weapon). Spells don't:
they are named by FFX's own command names.

## Principles

1. **Find by looking; browse second.** The modder stands in front of the effect in PIE and picks it there.
   The catalog tree stays for effects that are hard to reach in play, and for looking things up.
2. **Identify by making it vanish.** The cheapest unambiguous answer to "which row is the glow" is hiding a
   row and watching what disappears. Hiding is already UE5-side and instant, and FFX's own window is off by
   default, so what the modder sees is exactly what hiding changes.
3. **Names help; they are never keys.** Keys stay the definition, magic id and (source, effNo). Names come
   from FFX's data where it has them, then from a shipped table, then from the modder's rule name.
4. **One look, one row.** When several definitions make up one thing on screen (the save sphere's shell,
   light and glow), the tab offers them as one row that sets all three, and still lets each part be set on
   its own.

## Data: what we have and what we can get

| Data | Source | When | Status |
|---|---|---|---|
| Owner of every effect draw (fp entry, magic id, battle effect key) | `EffectOwnership` + `EffectDrawScope`, render thread | live | have (used only for suppression) |
| Every fp entry of the loaded room: run state, position, rotation, scale | `FpPart[128]` 0xD2C260 | live | published every game update on `ffx.level.effects` |
| What an fp entry is bound to: character bone, map group or map part | `FpBind[128]` 0xD30260 | live | a character bone is published on `ffx.level.effects`; a map group or part is readable |
| Bound character → its model → its name (e.g. `chr_savesphere001`) | `UFFXActorSubsystem` + Fahrenheit `ObjectId` names | live | have, both sides |
| fp entry authored transform, script ID, group | room file, MAP1 section 10 | static | have (proxy import, catalog key reader) |
| Definition → kind, rooms, entries per room | `level_effects.json` | static | have |
| Definition → HD texture paths (`fp/tex`, `et_tex`) | `FpTextureLookup` | static | have in the mod; not written to the catalog |
| Spell names, groups, who casts them | `spells.json` | static | have |
| Battle effect names (status auras, element auras, death, hit result), owners | `battle_effects.json` | static | have |
| Room's human name | `AtelGetSaveDicName(save_dic_index)` | live, save-point granularity | readable; `ffx.room` carries it as `PlaceName` |
| Room → human name for every room | none found | static | gap: curated area table (about 40 area prefixes) |
| Semantic names for single-room level effects ("left waterfall sheet") | none | — | gap: comes from picking and the modder's rule name |
| Static binding of fp entries to actors | field event scripts (fp bind calls by script ID) | static | gap: needs a field script scan like `AtelEffectCallScanner` |

Only the last three are true gaps. None blocks the design: picking covers them in play.

## Design

### 1. "Here now": the live view

A fourth segment at the start of the FFX Effects tab, shown while FFX runs:

```
[ Here now | Battle effects | Spells | Level effects ]
Besaid · map/bsil/bsil05 · 16 level effects running

▸ Save sphere              3 parts · in 80 rooms   bound to chr_savesphere001   FFX's effect
    shell                  mesh + sprites · 85 rooms                             FFX's effect
    light and sparkles     mesh + sprites + light · 82 rooms                     FFX's effect
    glow                   sprite field · 87 rooms                               NS_SaveGlow
▸ Near entry 0             4 parts · only here                                   Hide only
▸ Near entry 4             3 parts · only here                                   FFX's effect
  lens flare               only here                                             FFX's effect
  ...
Spells: Fira (82) playing ×1 · Battle effects: 2 playing, 14 seen this battle
```

- **Field.** Every running entry of the loaded room, grouped into looks (§4), each with its rule.
  The mod publishes every entry, not just replaced ones: index, run state, position and binding.
  That is 128 entries at most, already read each tick for the replaced ones.
- **Battle.** What's playing and what was seen this battle: the "Seen in battle" and playing data the
  battle and spell sections already have, flattened into one list.
- Rows are the same rows the other sections show, with the same stand-in menu. "Show in Level effects"
  jumps to the row in its catalog section.

### 2. Hover hides: identify by absence

Hovering a row hides its effect in UE5 while the pointer stays on it; a pin toggle keeps it hidden.
Hovering a look hides all its parts; hovering a part hides only that part. This works the same for all three
families, because suppression already does.

- **Preview hiding is never saved.** The subsystem publishes the map's rules plus a transient preview
  set into the suppression channel. The preview set is not written to the ReplacementMap.
- Known edge: FFX follows the UE5 that began playing last, so another one that starts playing takes over what is hidden.
  The preview then goes, and only with two editors playing.
  Accepted.

### 3. Labels in the viewport

A toggle in the tab ("Label effects") draws a small label at each running level effect, at its live
position: the look's name or the part's kind, plus "FFX's effect", the stand-in name or "Hidden".
Spells and battle effects get a label on their owner actor while they play.

- Clicking a label selects its row in the tab. Hovering the label hides the effect, as hovering the row does.
- A PIE debug draw is enough (`UFFXEffectHub`-side `DrawDebugString` or a UMG overlay). No GPU picking:
  the owner's position is known, so the label goes where the effect is.
- **Editor, without PIE.** FFX Proxies already places a billboard per fp entry in the room's level, tagged
  with its definition. Selecting a proxy selects its row in the tab (built); selecting a row selecting its proxies
  is not built.

### 4. Looks: grouping definitions that make one thing

A look is a set of definitions whose entries sit together.

- **In a room**, entries are clustered by authored position (and by shared binding target or script group
  when they have one). A cluster's definitions are one look in that room ("Near entry 0" until named).
- **Across rooms**, a cluster whose set of definitions recurs in several rooms is a recurring look: the
  save sphere's three definitions sit on consecutive entries in 68 of the 80 rooms that have all three.
  Identical room sets don't find it, since the three reach 87, 85 and 82 rooms; position and co-occurrence do.
- A look row's stand-in menu sets every part: one stand-in on the part chosen as the anchor, the rest
  hidden, or each part's own rule. Parts can still be set one by one.
- Looks are computed in the mod's Dump FFX from the room files, written into `level_effects.json`, and are
  not part of any key: a rule still names a definition.
- **Measure first:** cluster radius against bsil05 (three falls, mist around each, save sphere) and a few
  save-sphere rooms, before trusting it everywhere.

### 5. Names

In order, the first that exists:

1. The modder's rule name. This exists today.
2. A shipped names table, `effect_names.json`, keyed by definition, magic id or battle key, and by look.
   It's a small curated file, so the community can extend it. It would start with the multi-room
   definitions (156) and their looks, which covers the save sphere everywhere.
3. A name derived from FFX's data: a look bound to a character takes its model's name (`chr_savesphere001`
   → "Save sphere"), and an fp program with a lens flare behaviour reads "lens flare".
4. The kind, as today.

Rooms show the area name from a curated prefix table (bsil → Besaid), plus the live display name while
the room is loaded, then the level path.

### 6. Play: not done

Having FFX play an effect on request needs FFX in a particular place: a level effect only in its own room (FFX
holds the loaded room's fp table, and finds its textures by room-local VRAM address), battle effects and spells only
in a battle (magic files are battle code). The tab offers only what works with FFX booted, so it has no play
button. The calls are known if that changes: level effects restart through FpPart's run state as FUN_00729810
does, battle effects through FUN_0079ECA0 / FUN_0079EBA0, and spells through FFX's commandless magic slot
(FUN_00788c60 load, FUN_00788d60 run; no damage).

### 7. Pictures (later)

The catalog writes each definition's main texture paths, and a small `.dds.phyre` reader turns them into
thumbnails for the Browse sections. This is lower value than §1–3, since picking already shows the
effect itself. It's worth it for effects that are hard to reach in play.

## Walkthroughs

- **Save sphere glow.** Walk to any save sphere in PIE and open Here now. The "Save sphere" look is there
  (bound to `chr_savesphere001`, 80 rooms). Expand it and hover each part: the one whose hover removes the
  ground glow is the glow. Set its stand-in. It applies in every room with that definition.
- **Besaid waterfall.** Stand in bsil05 and turn on labels. Each fall carries a "Near entry N" look of
  sheet and mist. Hover to confirm, set the looks to Hide only, and place the new waterfall in the room's
  level. Optionally rename the looks ("Besaid falls, left"); the names are saved as rule names.
- **Lulu's Fire.** Unchanged: Spells › Party and aeon commands › Fire, or Here now while it plays.
- **A weapon trail.** Here now during battle lists it as playing or seen this battle. Hover to confirm.

## Order of work

1. Publish every fp entry of the loaded room (mod), add Here now (field part) and hover hides. Most of the
   payoff, on existing machinery.
2. Viewport labels in PIE, and proxy ↔ row selection in the editor.
3. Looks in Dump FFX, after measuring cluster radius on bsil05 and save-sphere rooms.
4. Names: area prefix table, binding-derived names, `effect_names.json` seeded with the save sphere.
5. Here now for battle and spells (data already in the sections).
6. Thumbnails.

## Open questions for the user

1. Is a shipped, community-editable names table acceptable, or should names come only from rules?
2. Should a look's stand-in menu offer "one stand-in for the whole look" (anchor part spawns, the others
   hide), or only set parts one by one?
3. Here now as a tab segment, or as its own panel docked beside the viewport?
