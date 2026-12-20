using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

/// <summary>
///     Bot: The player's pad and keyboard as UE5 writes them (FFXInputData.h). Reads as nothing pressed unless UE5's frame
///     counter advanced within <see cref="StaleTimeoutSeconds"/>, so a UE5 that stops writing leaves no key held.
/// </summary>
internal sealed class Ue5InputChannel
{
    private const string MmfName = "FFX_UE5_Input";
    private const int    MmfSize = 64;

    private const int FirstKeyboardCode = 0x1C;
    private const int KeyboardCodeCount = 128;

    private const int StickCount = 4;

    private const float StaleTimeoutSeconds = 0.5f;

    private const int OffsetFrame        = 0;
    private const int OffsetPadButtons   = 4;
    private const int OffsetSticks       = 8;
    private const int OffsetKeyboardKeys = 24;

    private readonly SharedMemoryChannel _channel = new();

    private uint  _lastObservedFrame;
    private float _timeSinceFrameChange;
    private bool  _isLive;

    public void Open(FhLogger logger) => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.Read, logger);

    // Bot: Once per game update, before FFX reads its devices.
    public void Follow(float deltaSeconds)
    {
        uint frame = _channel.ReadUInt32(OffsetFrame);
        if (frame != _lastObservedFrame)
        {
            _lastObservedFrame    = frame;
            _timeSinceFrameChange = 0f;
        }
        else
        {
            _timeSinceFrameChange += deltaSeconds;
        }

        // Bot: Frame 0 is a block UE5 never wrote.
        _isLive = frame != 0 && _timeSinceFrameChange < StaleTimeoutSeconds;
    }

    public bool IsDown(FfxButton button)
    {
        int bit = button - FfxButton.Square;
        return _isLive && (uint)bit < 32 && (_channel.ReadUInt32(OffsetPadButtons) & (1u << bit)) != 0;
    }

    public bool IsKeyDown(int keyboardCode)
    {
        int index = keyboardCode - FirstKeyboardCode;
        if (!_isLive || (uint)index >= KeyboardCodeCount) return false;
        return (_channel.ReadUInt32(OffsetKeyboardKeys + index / 32 * sizeof(uint)) & (1u << (index % 32))) != 0;
    }

    // Bot: axis as FFX's stick read numbers them: LX, LY, RX, RY.
    public float Stick(int axis)
        => _isLive && (uint)axis < StickCount ? _channel.ReadSingle(OffsetSticks + axis * sizeof(float)) : 0f;
}
