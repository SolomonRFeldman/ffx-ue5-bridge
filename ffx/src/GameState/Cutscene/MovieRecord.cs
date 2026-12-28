namespace FfxUe5;

// Bot: The channel ffx.cutscene: the movie FFX plays, or played last. Number counts up from 1 with each. Id is what FFX's
// scripts call it by, and Name its file's, ex. "OPN_us".
internal readonly record struct MovieRecord(int Number, bool Playing, int Id, string Name, int Frame);
