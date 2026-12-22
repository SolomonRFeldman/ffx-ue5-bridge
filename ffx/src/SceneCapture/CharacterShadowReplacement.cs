using System;
using System.Collections.Generic;

namespace FfxUe5;

// Bot: Whether UE5 replaces the current room's character shadows. FFX lays everyone's into one mesh it builds each frame,
// which UE5 lists as a shape of the room under the name of its shader.
internal sealed class CharacterShadowReplacement
{
    private const string ShapeName = "ChrY0Shadow";

    private readonly HashSet<string> _levels = new(StringComparer.OrdinalIgnoreCase);

    private volatile bool _isActive;

    public bool IsActive => _isActive;

    public void SetSuppression(IReadOnlyList<(string Cluster, string Shape)> entries)
    {
        _levels.Clear();
        foreach ((string level, string shape) in entries)
        {
            if (shape == ShapeName) _levels.Add(level);
        }
    }

    public void OnGameUpdate(string level) => _isActive = _levels.Contains(level);
}
