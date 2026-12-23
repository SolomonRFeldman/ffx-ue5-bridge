# Face calibration

FFX Face (FFXBridge's `FFXAnimNode_Face`) retargets FFX's close-up face rigs onto MetaHuman expression curves. It
holds a calibration per close-up model, `MetaHumanFaceRest()` in `FFXFaceMetaHumanRest.cpp`. `calibrate.py` measures it
from Dump FFX's extract and writes that file:

```
python ue5-tools/face-calibration/calibrate.py [<Dump FFX extract folder>]
```

The extract defaults to `mods/ffx-ue5-bridge/extract` in the Fahrenheit folder (Dump FFX's `skeletons` and `motion` folders). It needs numpy.

Per model it measures, in the face root's axes and eye spacings:

- **Carriers.** FFX's skin blends each face spot (jaw, lower lip, mouth corners, lower lids, brows) over several
  joints. Over the skin a spot's joint owns, each carrying joint's weight and where its share sits at bind.
- **Still offsets.** The median face the model's own idle clips hold wherever the mouth never moves, negated, so FFX's
  moves read from the face its animators treat as neutral.
- **Lid shut.** The left upper lid's turn at which its skinned margin meets the lower lid's (the right one's where
  the left lids carry no skin there).

Two things are set by eye, in `calibrate.py`: each model's held **Expression** (Wakka's grin, Auron's scarred eye) and
Lulu's lid shut, since her skin's margins miss where FFX shows her eye shut.

To add a model, add it to `MODELS` with its Expression, run the script, then rebuild the plugin. Running it again
leaves the file unchanged unless the extract or the measurements changed.
