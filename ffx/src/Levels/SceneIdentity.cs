namespace FfxUe5;

internal readonly record struct SceneIdentity(
    string LevelName, // ex. "map/bsil/bsil05"
    string DisplayName,
    bool   ScriptTakeover);
