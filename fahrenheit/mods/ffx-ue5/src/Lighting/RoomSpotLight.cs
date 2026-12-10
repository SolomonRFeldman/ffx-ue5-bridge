using System;

namespace FfxUe5;

// Bot: How lit FFX finds the player's spot once it comes to rest in a room, held for the rest of that room, so the
// room's lights don't follow the player in and out of shade. Until it rests, the last room's value stays.
internal sealed class RoomSpotLight
{
    private const float RestingStep = 0.001f;

    private int _room = -1;
    private bool _resting;
    private float? _previous;

    public float Value { get; private set; } = 1.0f;

    public void Update(int room, float? playerSpotLight)
    {
        if (room != _room)
        {
            _room = room;
            _resting = false;
            _previous = null;
        }
        if (_resting || playerSpotLight is not { } spotLight) return;

        if (_previous is { } previous && MathF.Abs(spotLight - previous) < RestingStep)
        {
            Value = spotLight;
            _resting = true;
        }
        _previous = spotLight;
    }
}
