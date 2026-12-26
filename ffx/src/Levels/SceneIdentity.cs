namespace FfxUe5;

// Bot: The channel ffx.scene.
internal readonly record struct SceneIdentity(
    string LevelName, // ex. "map/bsil/bsil05"
    string DisplayName,
    bool   ScriptTakeover);
