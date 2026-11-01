# FFX performance investigation

Complete record, 2026-08-15 to 2026-08-16. Two problems that looked like one: **cost** (the mod was
5.5x the price of the game it instruments) and **contention** (FFX collapsed whenever UE5 ran).
Both are resolved. The contention mechanism is understood only partially, and is parked deliberately.

`ffx-gpu-budget.md` holds the full per-subsystem cost table and the measurement method. Its closing
section on contention is **superseded by this document**.

---

# Part 1: Cost

## The finding

The mod cost **4.597 ms** against vanilla FFX's **0.830 ms** - 5.5x the game it instruments - and one
thing was 59% of it.

`SceneMaterialColourCapture.Copy` issued a `CopySubresourceRegion` of **16 bytes** out of the pixel
shader's cb0 into a structured buffer slot, one to three times per captured draw. At ~1000 per frame
that is **~2.7 us per copy**: command and barrier overhead, not data movement. About 24 KB of real
payload delivered through a thousand driver commands.

| component | ms | share |
|---|---|---|
| per-draw cb0 span copies | **2.732** | **59%** |
| vanilla FFX | 0.830 | 18% |
| GS/SO capture pass | 0.294 | 6% |
| UI mirror | 0.223 | 5% |
| geometry publish | 0.029 | 1% |
| texture sharing | 0.000 | 0% |
| non-additive residual | 0.489 | 11% |

## Everything identified by inspection measured to zero

All three "obvious waste" items found by reading the code before measuring:

- **Geometry publish** copies a full 16384x33 RGBA32F texture each way every frame (~8.65 MB) when a
  typical frame uses 5-10 of its 33 rows. **0.029 ms.** Bounding the copy is worth nothing.
- **UI mirror** clears and copies two 2560x1440 targets every frame regardless of content, and
  re-issues every qualifying UI draw. **0.223 ms.**
- **Texture sharing** clones every drawn texture and re-copies it in full every 60 frames, forever,
  for assets that never change. **0.000 ms.**

That is ~135 MB/frame of copy traffic, about 0.2-0.3 ms on a 3090. **Bandwidth was never the
constraint; command count was.**

## The fix

FFX builds cb0 in ordinary CPU memory before handing it to the driver, so the mod now reads the spans
out of that memory as the game writes them and uploads every draw's worth in **three
`UpdateSubresource` calls at publish** instead of a thousand `CopySubresourceRegion` calls during the
frame.

Reaching the write needed a hook only the runtime can install - `IFhPlatformUser` is internal, so a
mod cannot bind D3D11 hooks at platform-bind time. Fahrenheit gained `Map`/`Unmap` and
`UpdateSubresource` hooks plus `BufferUnmapping` and `BufferUpdating` events; `ConstantBufferShadow`
keeps the CPU copy.

**FFX never maps its pixel cb0.** Measured: 146k unmaps in one run, not one of them this buffer. It
is a 7200-byte `USAGE_DEFAULT` buffer written entirely through `UpdateSubresource`, so the `Map`-only
version of the shadow silently captured nothing - see "Silent failure modes" below.

| | GPUBusy, solo, locked clocks |
|---|---|
| vanilla | 0.830 ms |
| no material capture at all | 1.898 ms |
| **mod, fixed** | **1.925 ms** |
| mod, before | 4.597 ms |

Material capture went **2.732 -> 0.027 ms**, a hundredfold. The mod now costs 2.3x the game rather
than 5.5x, and vanilla FFX is the largest single line item in the frame.

---

# Part 2: Contention

## The false trail

With the cost fixed, FFX still collapsed whenever UE5 ran. Every contended measurement used
PresentMon's `MsGPUBusy`, which produced a coherent and completely wrong picture: a **16.6x
dilation**, `MsGPUWait` of **0.00 on every bad frame**, and the conclusion that *"FFX is never denied
the GPU, its own work simply takes longer in wall clock."*

From that followed an arithmetic - "every millisecond removed buys ~16 ms of contended headroom" -
and a roadmap built on stripping FFX's rasterisation to reach ~1.3 ms.

**All of it was an artifact.** One capture holds both states back to back at identical locked clocks:

| | t = 0 - 2.27 s | t = 2.27 - 6.08 s |
|---|---|---|
| MsGPUBusy | **2.05 ms** | 33.5 ms |
| MsGPUWait | 31.3 ms | **exactly 0.00** |
| frame | 33.4 ms | 33.4 ms |
| GPU util / power | 12% / 157 W | 95% / 339 W |

`MsGPUWait` is definitionally `MsGPUTime - MsGPUBusy` (verified: 33.94 - 22.16 = 11.78). In the quiet
phase PresentMon resolves 31 ms of gap inside FFX's frame; from t=2.27 it reports exactly 0.00 for
150 consecutive frames, because the busy span swallows the whole frame once the gaps stop being
visible.

**A `MsGPUWait` of exactly 0.00 is the signature of the measurement failing, not a finding.** FFX's
real work was 2.05 ms, matching the 1.925 ms solo figure. It never became 16x more expensive.

## Trustworthy instrumentation

D3D11 timestamp queries written into FFX's own command stream, which stay meaningful while another
process interleaves. Design constraints learned the hard way:

- **`DONOTFLUSH`, always.** A blocking readback splits FFX's submission and perturbs the thing being
  measured. Use a deep ring (8 slots) and drop unready frames.
- **Track which marks were issued.** A frame that captures nothing never marks the publish pass, and
  reading an unissued timestamp query wedges the ring permanently. That bug cost a full run of zero
  samples.
- **Never a whole-frame span.** Tried and removed: FFX is frame-limited, so a Present-to-Present span
  always fills the frame whether contended or not. It tracked CPU frame time to within 0.06 ms.
- **Percentiles, not averages.** One loading hitch dominates a mean and a max. The entire effect
  lived between p95 and p99.

## What it showed

Same scene, only UE5's cap differing:

| p50/p95/p99/max ms, 300 frames | UE5 uncapped | UE5 capped 30 |
|---|---|---|
| gpu publish | 0.052 / 0.063 / **9.128** / **11.410** | 0.047 / 0.055 / 0.055 / 0.056 |
| cpu frame | 37.033 / 47.439 / 53.963 / 61.440 | 33.337 / 34.401 / 35.024 / 35.135 |

p50 moved 1.1x; p99 moved **166x**. The work was identical - only completion latency changed. So cost
does not multiply under contention, and the entire "buys 16 ms of headroom" roadmap was void.

Splitting the publish at the compute/copy boundary put the tail in the **dispatch** over FFX's own
private resources, not the shared-texture copies. And the mod turned out to be nearly irrelevant: at
p50 in the worst window, pack 0.029 + copy 0.025 + finalize CPU 0.065 = **0.12 ms of a 44.5 ms
frame**.

## The control experiment

The measurement that actually cracked it was launching a different application:

- A **packaged UE5 build** alongside FFX: no starvation, whatever was thrown at it.
- An **empty UE5 editor at Epic**: starved FFX *and* a second unrelated game, the latter to ~2 fps.

## The fix

`IDXGIDevice::SetGPUThreadPriority(+7)` on FFX's device, once, at platform bind. With the editor at
Epic, uncapped:

| editor at Epic | priority 0 | priority +7 |
|---|---|---|
| cpu frame p50 | 39.5 - 44.5 ms | **33.35 ms** |
| cpu frame p99 | 64 - 71 ms | **34.9 ms** |
| spikes > 40 ms | 244 | **13** (6 of them load hitches) |
| gpu pack p95 | ~0.04 ms | 8.3 - 9.1 ms (*unchanged*) |

Note the last row: **the GPU delay did not go away.** FFX simply stopped being the process that waits
for anything that matters. Nothing waits on the publish.

The full 2x2, both tiers unconstrained:

| | priority 0 | priority +7 |
|---|---|---|
| **Epic** | collapses | fine |
| **High** | fine | fine |

Two independent fixes, not equivalent: High avoids the trigger, **priority survives it**. Prefer
priority - no fidelity cost, no cap, and headroom as UE5 grows, since FFX needs ~2 ms of a 33 ms
frame.

## Mechanism - parked, not solved

Parked deliberately: the trigger is the UE5 editor specifically at Epic, Epic is not a setting worth
targeting even for shipped games, and priority removes the symptom.

**Load level is ruled out by measurement.** Both tiers ran unconstrained - no cap, no manual
headroom:

| | GPU util p50 | GPU power p50 | FFX |
|---|---|---|---|
| Epic, priority off | 95% | 339 W | **collapses** |
| High, priority off | 94% | 331 W | fine |

Same occupancy, opposite outcome.

**What differs is FFX's slack.** From the same captures:

| | MsGPUBusy p50 | MsGPUWait p50 |
|---|---|---|
| uncontended | 2.05 ms | 31.3 ms |
| High | 16.37 ms | 17.34 ms |
| Epic | 33.5 ms | **exactly 0.00** |

At High, FFX's work completes by ~16 ms leaving ~17 ms of slack. At Epic it stretches across the
whole frame with no resolvable gap, so any jitter pushes past the deadline. Priority works by pulling
completion earlier and restoring the slack.

Caveat: `MsGPUBusy` is unreliable in absolute terms - 16.37 is not FFX doing 16 ms of work. But
"17 ms of gap resolvable" versus "exactly 0.00 across 150 consecutive frames" is a qualitative
difference in the timeline, not a magnitude read off the number.

Best unproven guess at why identical occupancy spreads FFX's work differently: **granularity** -
longer individual work units at Epic, so FFX's interleaved slices land further apart. Untested.

## Dead ends - do not re-derive

- **The 16.6x dilation** and everything computed from it.
- **"Every millisecond removed buys ~16 ms of headroom."** Cost does not multiply.
- **The rasterisation-stripping endgame** to ~1.3 ms.
- **"It is not GPU exhaustion" / "it is workload shape."** Neither survives the 95% vs 94% comparison.
- **"Epic is simply more load."** 95% vs 94% util, 339 vs 331 W.
- **"High leaves headroom."** High ran unconstrained and was fine.
- **The publish tail.** A near-constant ~8-10 ms in *every* configuration, including ones where FFX
  paces perfectly. Nothing waits on it. It tracks nothing.
- **Cross-process texture sharing.** Killed twice: `ffx.Bridge.ShareEnabled 0` changed nothing, and
  the split marks put the tail in a private-resource dispatch.
- **VRAM pressure** (8.2 of 24 GB) and **CPU starvation** (~32% util).
- **Raw bandwidth.** ~135 MB/frame, 0.2-0.3 ms.
- **Frame-sync / lockstep as a performance fix.** It coordinates logical frames, not GPU queues.
  Keep it for state agreement.
- **Per-draw `SOSetTargets` drains, per-draw `Get*` polling, hook detour overhead.** Each was a
  few-percent contended `MsGPUBusy` delta, i.e. measured blind - but all are rounding errors against
  a 0.12 ms total, so there is nothing to re-open.

---

# Applying the fix

**Not currently in the tree** - the investigation scaffolding was rolled back. To re-apply:

1. `QueryInterface` the D3D11 device for `IDXGIDevice` (`54ec77fa-1377-44e6-8c32-88fd5f44c84c`).
2. Call `SetGPUThreadPriority(7)` on it, once, at platform bind.
3. Release both the DXGI device and the `GetDevice` reference.

`IDXGIDevice` vtable slots: IUnknown 0-2, IDXGIObject 3-6, `GetAdapter` 7, `CreateSurface` 8,
`QueryResourceResidency` 9, **`SetGPUThreadPriority` 10**, **`GetGPUThreadPriority` 11**.

**Read the value back, do not trust the HRESULT** - the call can return `S_OK` while the driver
ignores it. Log requested and applied together. If it reads back 0 while requesting 7, the run is
void.

`build.ps1` builds into the mod's `bin`; the DLL FFX loads only changes when launch_fh.bat or start_ffx copies it out,
so a run started any other way runs the previous build.

# Measurement protocol - follow it exactly

Every rule below exists because breaking it invalidated real work.

1. **Lock both clocks.** `nvidia-smi -lgc 1950` and `-lmc 9501`; `-rgc` / `-rmc` after. Locking only
   the core lets memory float with load, so the heavier build gets more bandwidth and reads
   artificially cheap. Vanilla measured 4.289 ms at 810 MHz memory and 0.830 ms at 9502 - the
   clearest single demonstration that this game is bandwidth-bound.
2. **Verify in the CSV.** `GPUFrequency` and `GPUMemoryFrequency` flat within a run and identical
   between runs before comparing anything.
3. **FFX solo never boosts the GPU** - it idles the card to 210-1000 MHz. Solo and loaded runs are
   incomparable unless pinned.
4. **Do not normalise by clock.** A 9.3x core clock increase bought 1.34x. Memory- and command-bound,
   not ALU-bound.
5. **One state per capture**, and read log summaries from the *end* so booting and loading are
   excluded.
6. **Same FFX scene.** Scene cost varied 3.95 -> 6.72 ms across captures.
7. **Percentiles, not averages.**
8. **Always run a control load.** Launching a different application located this faster than every
   in-process measurement combined. Do it before theorising.

# Silent failure modes

The capture fails quietly. A broken shadow or classifier misclassifies draws; it does not crash or
log.

- **alpha cutout** - the sharpest tell. `materialSlot` of -1 makes the pack shader fall back to
  `float4(0,0,0,0)` for scalars, so the threshold reads 0 and nothing clips. Colour falls back to
  `float4(1,1,1,1)`, which looks correct - so a total capture failure presents as "everything fine
  except cutout". This is exactly how the `Map`-only cb0 shadow hid: perf looked fixed, the feature
  was off.
- **double-sided surfaces** - shadowed rasterizer state.
- **effect classification** - shadowed depth-stencil state; drift makes vfx render as scene geometry
  or vanish.
- **texture binding** - shadowed SRV slots.

**A perf win with no visual check is not a verified fix.** The broken and working cb0 shadows measured
1.939 vs 1.925 ms - indistinguishable.

# If it comes back

The one unmeasured region is FFX's own rendering. Bracket the draw range - a mark at the frame's
first hooked `DrawIndexed` and its last. Unlike a whole-frame span it is not pinned to the frame
limiter, so inflation there means something. Compare Epic-off against High-off, where pacing differs
by 11 ms at the median while everything currently measured stays flat.

Two items remain genuinely open and cheap:

- **What priority costs UE5.** Unmeasured. If the editor's fps drop is a few percent, ignore it;
  otherwise sweep the constant down (+1 or +2 may hold pacing at lower cost).
- **A residual ~30 s periodic spike**, 40-60 ms, present at both tiers and with priority on or off.
  Nothing of ours runs on that beat - our intervals at 30 fps are 2 s, 10 s and 60 s - and CPU
  finalize stays at 0.02-0.53 ms through all of them. External. Costs one or two frames.

# Where this leaves the architecture

Priority reorders who waits; it does not create capacity. FFX's GPU cost is irreducible *while we
capture geometry off the GPU every frame*, because the capture **is** the game's own draw with a
geometry shader attached - it cannot be optimised away, only deleted.

Asset + instance sync deletes it. Once UE5 holds the assets and FFX sends identity plus transforms,
FFX's GPU work collapses toward zero and GPU occupancy stops mattering at all. That milestone is the
structural answer to this whole document.

Frame **pacing** is a separate problem and neither fix touches it: two processes presenting to two
swapchains with no shared clock judder regardless of headroom. Only UE5 becoming the sole display
fixes that.
