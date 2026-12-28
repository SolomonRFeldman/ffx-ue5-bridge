using System;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: Reads where a grid's nodes are and how they are linked from its file, as FUN_00a45570 does as the grid opens.
internal static unsafe class SphereGridLayouts
{
    private const int GridModule      = 0x25;
    private const int FirstLayoutFile = 9;

    private const int HeaderBytes  = 0x10;
    private const int ClusterBytes = 0x10;
    private const int NodeShorts   = 6;
    private const int LinkShorts   = 4;

    public static SphereGridLayoutRecord Read(FfxSphereGrid grid)
    {
        string path = CdFiles.Path(GridModule, FirstLayoutFile + (int)grid);
        byte* file = CdFiles.Read(path, out _);
        if (file == null) throw new InvalidOperationException($"FFX has no sphere grid at {path}");

        try
        {
            short* header = (short*)file;
            (int clusters, int nodes, int links) = (header[1], header[2], header[3]);
            var layout = new SphereGridLayoutRecord([], []);

            short* node = (short*)(file + HeaderBytes + clusters * ClusterBytes);
            for (int index = 0; index < nodes; index++, node += NodeShorts) layout.Nodes.Add(new SphereNodePlace(node[0], node[1]));

            // Bot: FFX leaves out a link that leads nowhere.
            ushort* link = (ushort*)node;
            for (int index = 0; index < links; index++, link += LinkShorts)
                if (link[0] != link[1] && link[0] < nodes && link[1] < nodes) layout.Links.Add(new SphereNodeLink(link[0], link[1]));
            return layout;
        }
        finally
        {
            NativeMemory.AlignedFree(file);
        }
    }
}
