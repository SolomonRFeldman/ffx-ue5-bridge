using System;
using System.IO;
using System.IO.MemoryMappedFiles;

using FfxUe5;

namespace FfxGameHarness;

// Bot: Reads FFX_UE5_GameHarnessFrameRate (FFXGameHarnessFrameRateChannel.h), which exists only while a play session of
// an editor the harness launched runs. Opens it per read, so the harness never keeps it alive past the play session.
internal sealed class Ue5FrameRateReader
{
    private const string Name          = "FFX_UE5_GameHarnessFrameRate";
    private const int    Size          = 64;
    private const uint   LayoutVersion = 1;

    private const int OffLayoutVersion   = 0;
    private const int OffFramesPerSecond = 4;
    private const int OffPublishedUnixMs = 8;
    private const int OffShortestFrameMs = 16;
    private const int OffLongestFrameMs  = 20;
    private const int OffUserInputUnixMs = 24;

    // Bot: The play session republishes every second, so a reading this old means it has drawn nothing since.
    private static readonly TimeSpan StaleAfter = TimeSpan.FromSeconds(2);

    // Bot: The play session's FrameRate, or null when no play session publishes one. A layout mismatch reads as {error},
    // failing only this field of the status.
    public object? Read() => WithView<object>(view =>
    {
        uint layout = view.ReadUInt32(OffLayoutVersion);
        if (layout != LayoutVersion)
            return new { Error = $"UE5's frame rate channel is layout v{layout}, the harness reads v{LayoutVersion}: merge main into the checkout UE5's plugin was built in and start_ue5 again" };

        long publishedUnixMs = view.ReadInt64(OffPublishedUnixMs);
        if (publishedUnixMs == 0) return null;

        TimeSpan age = TimeSpan.FromMilliseconds(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds() - publishedUnixMs);
        if (age > StaleAfter) return FrameRate.Stopped;

        return FrameRate.Of(view.ReadSingle(OffFramesPerSecond), view.ReadSingle(OffShortestFrameMs), view.ReadSingle(OffLongestFrameMs));
    });

    // Bot: When the play session last saw input from the player, on any device; null with no play session, before any
    // input, or from a plugin that predates the field (it reads 0).
    public DateTime? LastUserInputUtc() => WithView<DateTime?>(view =>
    {
        long inputUnixMs = view.ReadUInt32(OffLayoutVersion) == LayoutVersion ? view.ReadInt64(OffUserInputUnixMs) : 0;
        return inputUnixMs == 0 ? null : DateTimeOffset.FromUnixTimeMilliseconds(inputUnixMs).UtcDateTime;
    });

    // Bot: The plugin creates the section zero-filled and writes its layout right after, so layout 0 is no reading yet.
    private static T? WithView<T>(Func<MemoryMappedViewAccessor, T?> read)
    {
        try
        {
            using MemoryMappedFile section = MemoryMappedFile.OpenExisting(Name, MemoryMappedFileRights.Read);
            using MemoryMappedViewAccessor view = section.CreateViewAccessor(0, Size, MemoryMappedFileAccess.Read);
            return view.ReadUInt32(OffLayoutVersion) == 0 ? default : read(view);
        }
        catch (FileNotFoundException)
        {
            return default;
        }
    }
}
