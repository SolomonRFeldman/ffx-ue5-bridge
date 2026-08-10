using System;

namespace FfxUe5;

// What FFX's asset paths look like: which name textures, which name interface art, and how to reduce
// the two ways one asset is addressed to a single comparable form.
internal static class FfxAssetPath
{
    private static readonly string[] TextureFileTypes = [".dds", ".phyre", ".swf", ".fgen", ".ico"];

    private static readonly string[] UiArtFolders = ["/menu", "/font", "/flash", "/2d/"];

    // FFX addresses one asset two ways - a batch names it "/FFX_Data/..." while the file it was
    // loaded from is "../../../FFX_Data/..." - so both are reduced to the identifying part.
    public static string Normalise(string path)
    {
        int root = path.IndexOf("FFX_Data", StringComparison.OrdinalIgnoreCase);
        return (root >= 0 ? path[root..] : path).Replace('\\', '/').ToLowerInvariant();
    }

    public static bool IsTexture(string path) => ContainsAny(path, TextureFileTypes);

    public static bool IsUiArt(string path) => ContainsAny(path, UiArtFolders);

    private static bool ContainsAny(string path, string[] fragments)
    {
        foreach (string fragment in fragments)
            if (path.IndexOf(fragment, StringComparison.OrdinalIgnoreCase) >= 0) return true;

        return false;
    }
}
