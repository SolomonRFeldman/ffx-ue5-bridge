namespace FfxUe5;

// Bot: The channel ffx.story: what the save says of the story. The bitfields are FFX's own; UE5's enums name their bits in
// order. CelestialWeapons and Affection go by character id. Captures has every monster that can be caught.
internal readonly record struct StoryRecord(
    int    Progress,
    uint   Primers,
    uint   JechtSpheres,
    uint   OptionalAeons,
    uint   AirshipPlaces,
    CelestialWeapon[] CelestialWeapons,
    int[]  Affection,
    CaptureRecord[] Captures);

internal readonly record struct CaptureRecord(int MonsterId, int Count);

internal enum CelestialWeapon : byte { NotFound, Found, HalfPowered, FullyPowered }

// Bot: The channel ffx.story.save: FFX's save data, byte for byte, for what has no name here.
internal readonly record struct SaveRecord(byte[] Bytes);
