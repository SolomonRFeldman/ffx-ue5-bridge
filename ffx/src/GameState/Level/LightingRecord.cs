using System.Collections.Generic;
using System.Numerics;

namespace FfxUe5;

// Bot: The channel ffx.level.lighting: what FFX lights its characters with. Rig directions are in render space.
internal readonly record struct LightingRecord(FfxRigLight[] Rig, Vector3 Ambient, FfxLevelFog Fog, List<FfxLevelLight> PointLights);
