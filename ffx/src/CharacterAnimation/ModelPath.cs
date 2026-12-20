namespace FfxUe5;

// Bot: FFX character model id -> model path (its cluster), mirrored by the plugin's FFXModelPath.h. An
// id is kind << 12 | number; 0x212B is chr/npc/n299. Kinds are FFX's own: FUN_00829c90 maps kind ->
// folder and FUN_00829d80 letter -> kind, for "chr/data/%s/%c%03d".
internal static class ModelPath
{
    private static readonly (int Kind, string Folder, char Letter)[] Kinds =
    [
        (0, "pc",  'c'),
        (1, "mon", 'm'),
        (2, "npc", 'n'),
        (3, "sum", 's'),
        (4, "wep", 'w'),
        (5, "obj", 'f'),
        (6, "skl", 'k'),
    ];

    public static bool ToPath(ushort modelId, out string path)
    {
        int kind   = modelId >> 12;
        int number = modelId & 0xFFF;

        foreach ((int Kind, string Folder, char Letter) entry in Kinds)
        {
            if (entry.Kind != kind) continue;

            path = $"chr/{entry.Folder}/{entry.Letter}{number:D3}";
            return true;
        }

        path = string.Empty;
        return false;
    }

    // Bot: The model's asset file within the cluster, the suffix Fahrenheit's cluster map matches.
    public static string AssetSuffix(string path)
    {
        string folder = path[(path.LastIndexOf('/') + 1)..];
        return $"{path}/mdl/d3d11/{folder}.dae.phyre";
    }
}
