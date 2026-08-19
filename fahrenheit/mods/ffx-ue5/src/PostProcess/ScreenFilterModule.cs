using System.IO;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Publishes each FFX screen filter as it starts and ends, so UE5 runs it on its own clock. Every
// mode is published verbatim; UE5 handles the ones it can render and ignores the rest.
[FhLoad(FhGameId.FFX)]
public sealed class ScreenFilterModule : FhModule
{
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_Sg_DrawFilter();

    private static FhMethodHandle<d_Sg_DrawFilter> SgDrawFilter
        => new(new FhMethodLocation("FFX.exe", 0x42C140));

    public const string MmfName = "FFX_UE5_ScreenFilters";
    public const int    MmfSize = 64;

    private const int  OffsetWriteCount = 0;
    private const int  OffsetRecords    = 4;
    private const int  RecordStride     = 4;
    private const uint RecordCapacity   = 8;

    private readonly ScreenFilterSlot[] _filters = new ScreenFilterSlot[ScreenFilterTable.SlotCount];
    private readonly bool[]             _running = new bool[ScreenFilterTable.SlotCount];

    private readonly SharedMemoryChannel _channel = new();

    private uint _writeCount;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, _logger);

        SgDrawFilter.hook(this, h_sg_draw_filter);
        return true;
    }

    private void h_sg_draw_filter()
    {
        SgDrawFilter.chain_from(h_sg_draw_filter).fnptr!();

        uint mask = ScreenFilterTable.ActiveMask;

        for (int slot = 0; slot < ScreenFilterTable.SlotCount; slot++)
        {
            ScreenFilterSlot current = ScreenFilterTable.Read(slot);

            // No frames left means a state write, not an effect; the bit clears on the next pass.
            update_slot(slot, current, ScreenFilterTable.IsActive(mask, slot) && current.FramesLeft > 0);
        }
    }

    private void update_slot(int slot, ScreenFilterSlot current, bool is_running)
    {
        bool was_running = _running[slot];
        _running[slot] = is_running;

        if (!is_running)
        {
            if (was_running) publish(_filters[slot], ScreenFilterEvent.Ended);
            return;
        }

        ScreenFilterSlot previous = _filters[slot];
        _filters[slot] = current;

        if (!was_running || is_restart(previous, current)) publish(current, ScreenFilterEvent.Started);
    }

    // Duration's meaning is mode-dependent - a fade's length in frames, a blur's amount - so it is
    // published raw for the handler to read.
    private void publish(ScreenFilterSlot filter, ScreenFilterEvent kind)
    {
        int at = OffsetRecords + (int)(_writeCount % RecordCapacity) * RecordStride;

        _channel.WriteByte (at + 0, (byte)filter.Mode);
        _channel.WriteByte (at + 1, (byte)kind);
        _channel.WriteInt16(at + 2, filter.Duration);

        // Written last, so a reader never pairs a new count with a half-written record.
        _channel.WriteUInt32(OffsetWriteCount, ++_writeCount);
    }

    // A held slot stays active, so a fresh effect shows as a mode change or a raised counter.
    private static bool is_restart(ScreenFilterSlot previous, ScreenFilterSlot current)
        => previous.Mode != current.Mode || current.FramesLeft > previous.FramesLeft;
}
