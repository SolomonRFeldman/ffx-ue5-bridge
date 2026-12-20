using System;
using System.Reflection;

using Fahrenheit;
using Fahrenheit.Gui;

namespace FfxUe5;

// Bot: Fahrenheit lays its full screen menus out for the window's size as they open and as the window resizes, when ImGui
// still reports the old size. Running its layout every frame, once ImGui has the new one, keeps an open menu to it.
internal sealed class SaveScreenLayout
{
    private Action? _layOut;

    public bool Install()
    {
        _layOut = typeof(FhGui).GetMethod("calc_aspect_helper", BindingFlags.Instance | BindingFlags.NonPublic)
                              ?.CreateDelegate<Action>(FhApi.Gui);
        return _layOut != null;
    }

    public void Refresh()
    {
        // Bot: A minimised window has no size to lay out for.
        if (_layOut == null || FhApi.Gui.display_size is not { X: > 0, Y: > 0 }) return;

        _layOut();
    }
}
