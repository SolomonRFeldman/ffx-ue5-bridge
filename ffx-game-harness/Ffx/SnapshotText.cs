using System;
using System.IO.MemoryMappedFiles;

using FfxUe5;

using static FfxUe5.SnapshotTextLayout;

namespace FfxGameHarness;

// Bot: A snapshot's text: FFX's level name, the option labels of the choice being picked, the battle, the results
// screen and FFX's frame rate, the last two null from a mod that doesn't publish them.
internal sealed record SnapshotText(string Level, string[] Options, BattleView? Battle, ResultsScreen? Results, FrameRate? Frames)
{
    public static SnapshotText None { get; } = new("", [], null, null, null);
}

// Bot: Reads FFX_UE5_GameHarnessText at the generation a snapshot names.
internal sealed class SnapshotTextReader : IDisposable
{
    private readonly GenerationalSectionReader<SnapshotText> _section = new(AnchorName, [LayoutVersion, .. LegacySnapshotText.Layouts], "snapshot text", Load);

    public bool IsLive => _section.IsLive;

    public SnapshotText? At(uint session, uint generation) => _section.At((session, generation));

    private static SnapshotText Load(MemoryMappedViewAccessor view, uint layout)
    {
        if (layout != LayoutVersion) return LegacySnapshotText.Load(view, layout);

        var json = new byte[view.ReadUInt32(OffJsonBytes)];
        view.ReadArray(OffJson, json, 0, json.Length);
        SnapshotPayload payload = SnapshotPayload.Decode(json);
        return new SnapshotText(payload.Level, payload.Options, payload.Battle is { } battle ? BattleViews.From(battle) : null, payload.Results, payload.Frames);
    }

    public void Dispose() => _section.Dispose();
}
