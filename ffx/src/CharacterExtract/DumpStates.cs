namespace FfxUe5;

// Bot: The message ffx.dump, which the plugin's FFXSourceDumpClient sends: dump the whole game. Request is its number.
internal readonly record struct DumpRequest(uint Request);

internal enum DumpStage : byte { Running, Done, NotReady, Failed }

// Bot: The channel ffx.dump: how the dump last asked for is getting on.
internal readonly record struct DumpProgress(uint Request, DumpStage Stage, int Done, int Total, int Clips, int Errors, int Skeletons);
