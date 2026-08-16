# FFX GPU frame budget

Measured 2026-08-15. Everything here is from PresentMon's `MsGPUBusy` on FFX.exe, one compile-time
gate per subsystem, FFX running solo with GPU clocks locked.

> **The solo numbers below stand** - `MsGPUBusy` is reliable when nothing else is on the GPU.
> **Every contended claim in this file is superseded by `ffx-performance-investigation.md`**, which
> shows `MsGPUBusy` stops resolving FFX's frame once another process interleaves. Specifically dead:
> the 16.6x dilation, `MsGPUWait` 0.00 meaning "never denied the GPU", and "GPU saturation is ruled
> out". See the "Cost and contention are separate problems" section at the end - read it only for the
> capture-pass fps figures, which came from frame rate rather than `MsGPUBusy` and are sound.

## Method

```
nvidia-smi -lgc 1950        # core clock, pinned
nvidia-smi -lmc 9501        # memory clock, pinned
nvidia-smi -rgc && -rmc     # release afterwards
```

Each run is ~5 s of a fixed scene. Every capture was verified to have `GPUFrequency` and
`GPUMemoryFrequency` flat and identical across runs before being compared - PresentMon logs both per
frame. Frame budget at 30 fps is 33.3 ms.

Measurement traps that invalidated an afternoon of earlier numbers:

- **FFX solo never boosts the GPU.** On its own it is a few percent load, so the card idles down to
  210-1000 MHz. Solo and loaded runs are not comparable unless clocks are pinned.
- **Core-clock scaling is not linear here.** A 9.3x core clock increase bought a 1.34x speedup, so
  normalising unlocked runs by frequency produces garbage. The workload is memory- and
  command-bound, not ALU-bound.
- **Locking the core clock frees the memory clock to float.** It then boosts with load, so the
  heavier build gets more bandwidth and reads artificially cheap. Lock both or neither.
- Vanilla FFX went from 4.289 ms to 0.830 ms purely on memory clock (810 -> 9502), which is the
  clearest single demonstration that this game is bandwidth-bound.

## Results

| component | ms | share |
|---|---|---|
| per-draw cb0 span copies | **2.732** | **59%** |
| vanilla FFX | 0.830 | 18% |
| GS/SO capture pass | 0.294 | 6% |
| UI mirror | 0.223 | 5% |
| geometry publish | 0.029 | 1% |
| texture sharing | 0.000 | 0% |
| non-additive residual | 0.489 | 11% |
| **full mod** | **4.597** | |

Raw runs:

```
vanilla                 0.830 ms   (0.793 - 1.261)
probes off              1.898 ms   (1.861 - 1.967)
cb spans off            1.865 ms   (0.200 - 7.272)
capture pass off        4.303 ms   (4.235 - 4.544)
ui mirror off           4.374 ms   (4.261 - 4.625)
publish off             4.568 ms   (4.412 - 4.947)
full mod                4.597 ms   (4.442 - 5.104)
texture share off       4.608 ms   (4.561 - 4.821)
```

The decomposition has ~11% slack: individual deltas sum to 4.108 against a 4.597 total. That is
expected - disabling one component lets the others overlap better in the pipeline and absorb some of
its cost, so every delta reads slightly low. Treat the table as proportions, not exact figures.

Two independent gates cross-validate the headline: all-probes-off lands at 1.898 ms and
cb-spans-only-off at 1.865 ms, so texture sharing contributes nothing and the entire probe cost is
the copies.

## The finding

**The mod costs 5.5x the game it instruments, and one thing is 59% of it.**

`SceneMaterialColourCapture.Copy` issues a `CopySubresourceRegion` of **16 bytes** out of the pixel
shader's cb0 into a structured buffer slot, once to three times per captured draw. At roughly a
thousand of them per frame that is **~2.7 us per copy** - GPU command and barrier overhead, not data
movement. About 24 KB of actual payload is being delivered through a thousand driver commands.

Two candidate reasons the per-copy cost is that high, neither confirmed:

- each copy is a separate command with its own barrier against a destination that is also bound as
  an SRV to the pack shader;
- the source is a `D3D11_USAGE_DYNAMIC` constant buffer the game re-maps with `MAP_WRITE_DISCARD`
  before every draw, so each copy may force the driver to resolve the current rename.

## What measured to zero

All three of the "obvious waste" items identified by inspection before measuring:

- **Geometry publish** copies the full 16384x33 RGBA32F texture every frame (~8.65 MB each way) when
  a typical frame occupies 5-10 of its 33 rows. Cost: 0.029 ms. Bounding the copy is worth nothing.
- **UI mirror** clears and copies two 2560x1440 targets every frame whether or not anything was
  mirrored into them, and re-issues every qualifying UI draw a second time. Cost: 0.223 ms total.
- **Texture sharing** clones every drawn texture and re-copies it in full every 60 frames, forever,
  for assets that never change after upload. Cost: 0.000 ms.

Roughly 135 MB/frame of copy traffic across those three, which is about 0.2-0.3 ms on this card.
Bandwidth was never the constraint; command count is.

## The fix, and what it bought

The copies are gone. FFX builds cb0 in ordinary CPU memory and hands it to the driver, so the mod
now reads the spans out of that memory as the game writes them and uploads every draw's worth in
**three `UpdateSubresource` calls at publish** instead of a thousand `CopySubresourceRegion` calls
during the frame.

Getting at the write needed a hook at a point only the runtime can install - `IFhPlatformUser` is
internal, so a mod cannot bind D3D11 hooks at platform-bind time. Fahrenheit gained `Map`/`Unmap`
and `UpdateSubresource` hooks and two events, `BufferUnmapping` and `BufferUpdating`;
`ConstantBufferShadow` in the mod keeps the CPU copy.

**FFX never maps its pixel cb0.** Measured: 146k unmaps in one run and not one of them this buffer.
It is a 7200-byte `USAGE_DEFAULT` buffer written entirely through `UpdateSubresource`, so the
`Map`-only version of the shadow silently captured nothing. The failure was invisible in the
profile - `materialSlot` fell to -1 everywhere and the pack shader's fallbacks are
`float4(1,1,1,1)` for colour, which looks correct, and `float4(0,0,0,0)` for scalars, which
silently disables alpha cutout. Perf looked fixed; the feature was off.

Result at locked clocks, solo:

| | GPUBusy |
|---|---|
| vanilla | 0.830 ms |
| no material capture at all | 1.898 ms |
| **mod, fixed** | **1.925 ms** |
| mod, before | 4.597 ms |

Material capture went **2.732 ms -> 0.027 ms**, a hundredfold. Mod overhead over vanilla went
3.767 -> 1.095 ms, so the mod costs 2.3x the game rather than 5.5x. Vanilla FFX is now the largest
single line item in the frame.

Under UE5 running and streaming, FFX holds **30.1 fps at 96% GPU utilisation** where it was 14 fps.
That is the cost reduction multiplying through the dilation rather than the dilation being fixed:
1.925 ms x 16.6x dilation is ~32 ms, against 32.9 ms measured. The margin is about 1%, and peak
frames still reach 54.8 ms GPUBusy.

## Cost and contention are separate problems

The GS/SO capture pass is only **0.294 ms** of work, yet it is what collapses FFX to 14 fps when UE5
runs uncapped:

| | GPUBusy | frame | fps |
|---|---|---|---|
| capture pass ON | 68.73 ms | 71.37 ms | 14.0 |
| capture pass OFF | 24.28 ms | 33.13 ms | 30.2 |

Same GPU utilisation (90-93%), same scenes, one gate different. `MsGPUWait` is 0.00 on every bad
frame, so FFX is never denied the GPU - its own work simply dilates 8.7x in wall clock against 3.65x
with the pass off. Fixing the cb0 copies does not help this, and fixing this does not help the cost.

Ruled out by measurement, do not revisit:

- raw bandwidth;
- per-draw `SOSetTargets` pipeline drains (implemented and tested: 66.63 vs 68.73 ms contended, i.e.
  noise, and reverted);
- GPU saturation as such - vanilla FFX coexists fine at 84% utilisation;
- frame-sync/lockstep as a performance mechanism. It coordinates logical frames, not GPU queues.
  Real exclusivity means blocking UE5 on FFX, which converts FFX's cost into a direct tax on UE5's
  frame budget.

Still open: whether the capture pass's damage is the geometry shader executing - the scene path
hands the game's own VS bytecode to `CreateGeometryShaderWithStreamOutput`, so every captured vertex
runs the vertex program twice - or the stream-output writes. The gate that separates them is binding
the GS while passing no SO target.

`t.MaxFPS 60` in UE5 is the workaround that works today: FFX holds a flat 30 fps at 67% utilisation.
