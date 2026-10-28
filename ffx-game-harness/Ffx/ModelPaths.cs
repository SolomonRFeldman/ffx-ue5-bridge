namespace FfxGameHarness;

// Bot: FFX model ids (kind << 12 | number) as the paths the ReplacementMap uses, e.g. 0x212B = chr/npc/n299.
internal static class ModelPaths
{
    private static readonly (string Folder, char Prefix)[] Kinds =
    {
        ("pc", 'c'), ("mon", 'm'), ("npc", 'n'), ("sum", 's'), ("wep", 'w'), ("obj", 'f'), ("skl", 'k'),
    };

    public static string Describe(int modelId)
    {
        int kind = modelId >> 12;
        return kind < Kinds.Length
            ? $"chr/{Kinds[kind].Folder}/{Kinds[kind].Prefix}{modelId & 0xFFF:000}"
            : $"model 0x{modelId:X4}";
    }
}
