using System.Linq;
using System.Threading;

namespace FfxUe5;

/// <summary>Bot: Phyre joypad button semantics.</summary>
public enum FfxButton
{
    Square = 0x0B,
    Cross = 0x0C,
    Circle = 0x0D,
    Triangle = 0x0E,
    L1 = 0x0F,
    R1 = 0x10,
    L2 = 0x11,
    R2 = 0x12,
    Select = 0x13,
    Start = 0x14,
    L3 = 0x15,
    R3 = 0x16,
    DPadUp = 0x17,
    DPadRight = 0x18,
    DPadDown = 0x19,
    DPadLeft = 0x1A,
}

/// <summary>Bot: Stick offsets on the input manager. Each holds a float from -1 to 1; -1 Y is up.</summary>
public enum FfxStickAxis
{
    LeftX = 0x8C,
    LeftY = 0x90,
    RightX = 0x94,
    RightY = 0x98,
}

/// <summary>
///     Bot: Something that decides what FFX's pad reads. Called once per input-manager commit on the game thread,
///     after the devices have written the manager and after every lower-priority source.
/// </summary>
public interface IFfxPadSource
{
    void Apply(FfxInputManager manager);
}

/// <summary>
///     Bot: Drives FFX's controller input through <see cref="IFfxPadSource"/>s, applied in priority order by
///     <see cref="FfxInputDriverModule"/> each time FFX's input manager commits a frame. Works with or without a
///     physical controller.
/// </summary>
public static class FfxInput
{
    private static readonly Lock _lock = new();

    private static (IFfxPadSource Source, int Priority)[] _sources = [];

    /// <summary>Bot: A higher <paramref name="priority"/> applies later, so it wins.</summary>
    public static void Attach(IFfxPadSource source, int priority)
    {
        lock (_lock)
            Volatile.Write(ref _sources, [.. _sources.Append((Source: source, Priority: priority)).OrderBy(s => s.Priority)]);
    }

    internal static void Apply(FfxInputManager manager)
    {
        foreach ((IFfxPadSource source, _) in Volatile.Read(ref _sources))
            source.Apply(manager);
    }
}
