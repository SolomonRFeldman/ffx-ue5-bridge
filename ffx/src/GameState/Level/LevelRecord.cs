using System.Numerics;

namespace FfxUe5;

// Bot: The channel ffx.level: the level FFX has loaded, ex. "map/bsil/bsil05" or a battle's "btlmap/bsil/bsil05_a", and the one it
// is about to load, "" when none is known. Compiled into ffx-game-harness as well, as the ground is, so none of it holds a
// Fahrenheit type.
internal readonly record struct LevelRecord(string Name, string NextName);

// Bot: The channel ffx.level.ground: the walkmesh FFX has loaded, in field units. Shaded says whether its corners' light counts
// here.
internal readonly record struct GroundRecord(Vector3[] Points, GroundTriangle[] Triangles, bool Shaded);

// Bot: Corners A to C index the points, and Across gives the triangle on the other side of an edge, -1 at a wall. Lit is how
// lit FFX finds a character at each corner: 0.15 dark to 1 fully lit.
internal readonly record struct GroundTriangle(
    int A, int B, int C,
    int AcrossAB, int AcrossBC, int AcrossCA,
    bool Walkable,
    float LitA, float LitB, float LitC);
