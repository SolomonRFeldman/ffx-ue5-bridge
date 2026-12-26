namespace FfxUe5;

// Bot: The message ffx.level-extract, which the plugin's FFXLevelExtractClient sends: write a level cluster's geometry to
// a file. Request is its number.
internal readonly record struct LevelExtractRequest(uint Request, string ClusterPath, string OutputPath);

internal enum LevelExtractOutcome : byte { Success, NoData, NotReady, Error }

// Bot: The channel ffx.level-extract: how the last request ended.
internal readonly record struct LevelExtractAnswer(uint Request, LevelExtractOutcome Outcome);
