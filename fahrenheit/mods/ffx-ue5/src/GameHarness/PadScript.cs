using System;
using System.Collections.Generic;

namespace FfxUe5;

// Bot: A complete pad state: every button and both sticks, so no other input source leaks through.
internal readonly record struct PadState(IReadOnlySet<FfxButton> Pressed, float LeftX, float LeftY, float RightX, float RightY)
{
    public static PadState Neutral { get; } = new(new HashSet<FfxButton>(), 0, 0, 0, 0);
}

// Bot: The harness's pad source. A scripted state is held for a number of game ticks, then one neutral tick so no button
// stays latched on a pad no real device rewrites; while held it overrides every other source and device. Tick() runs
// after each frame's poll.
internal sealed class PadScript : IFfxPadSource
{
    private static readonly FfxButton[] _buttonBits = Array.ConvertAll(GameHarnessLayout.ButtonNames, Enum.Parse<FfxButton>);

    private PadState? _held;
    private uint      _keysThisPoll;
    private uint      _scriptedPolls;
    private uint      _ticksLeft;
    private bool      _releasing;

    public uint TicksLeft => _ticksLeft + (_releasing ? 1u : 0u);

    public uint ScriptedPolls => _scriptedPolls;

    public static PadState FromWire(uint buttonMask, ReadOnlySpan<uint> axisBits)
    {
        var pressed = new HashSet<FfxButton>();
        for (int bit = 0; bit < _buttonBits.Length; bit++)
            if ((buttonMask & (1u << bit)) != 0)
                pressed.Add(_buttonBits[bit]);

        return new PadState(pressed, BitConverter.UInt32BitsToSingle(axisBits[0]), BitConverter.UInt32BitsToSingle(axisBits[1]),
                            BitConverter.UInt32BitsToSingle(axisBits[2]), BitConverter.UInt32BitsToSingle(axisBits[3]));
    }

    public void Hold(PadState state, uint ticks)
    {
        if (ticks == 0)
        {
            Release();
            return;
        }

        _ticksLeft = ticks;
        _releasing = false;
        _held = state;
    }

    public void Release()
    {
        _ticksLeft = 0;
        _releasing = true;
        _held = PadState.Neutral;
    }

    // Bot: Sets raw input manager bits for the next poll only, on top of whatever else the pad reads.
    public void PressKeys(uint managerBits)
    {
        _keysThisPoll |= managerBits;
    }

    public void Tick()
    {
        if (_releasing)
        {
            _releasing = false;
            _held = null;
            return;
        }

        if (_ticksLeft > 0 && --_ticksLeft == 0)
            Release();
    }

    public void Apply(FfxInputManager manager)
    {
        if (_held is { } held)
        {
            ApplyHeld(manager, held);
            _scriptedPolls++;
        }
        manager.Buttons |= _keysThisPoll;
        _keysThisPoll = 0;
    }

    private static void ApplyHeld(FfxInputManager manager, PadState state)
    {
        uint buttons = 0;
        foreach (FfxButton button in state.Pressed)
            buttons |= manager.MaskFor(button);
        manager.Buttons = buttons;

        manager.SetAxis(FfxStickAxis.LeftX,  state.LeftX);
        manager.SetAxis(FfxStickAxis.LeftY,  state.LeftY);
        manager.SetAxis(FfxStickAxis.RightX, state.RightX);
        manager.SetAxis(FfxStickAxis.RightY, state.RightY);
    }
}
