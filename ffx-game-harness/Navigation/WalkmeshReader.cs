using System.Linq;

using FfxUe5;

namespace FfxGameHarness;

// Bot: Reads the walkmesh FFX has loaded, as it sends UE5's level subsystem.
internal sealed class WalkmeshReader
{
    private readonly ChannelStateReader<GroundRecord, Walkmesh> _channel = new("ffx.level.ground", "walkmesh", WalkmeshOf);

    public Walkmesh Current() => CurrentKeyed().Section;

    public (string Key, Walkmesh Section) CurrentKeyed()
        => _channel.TryGetKeyed() is { Value.Triangles.Length: > 0 } loaded ? loaded : throw new HarnessException("FFX has no walkmesh loaded here (title screen, or a room without one)");

    private static Walkmesh WalkmeshOf(GroundRecord ground) => new(ground.Points,
        [.. ground.Triangles.Select(t => new WalkTriangle(t.A, t.B, t.C, t.AcrossAB, t.AcrossBC, t.AcrossCA, t.Walkable))]);
}
