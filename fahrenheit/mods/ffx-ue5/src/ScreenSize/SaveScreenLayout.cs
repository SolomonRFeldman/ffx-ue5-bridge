using System;
using System.Reflection;

using Fahrenheit;
using Fahrenheit.Gui;

namespace FfxUe5;

// Bot: Fahrenheit lays its save screen out for the window's size only as it opens, in FhSaveUi's private post_open,
// which does nothing else. Running it every frame keeps the layout to the window's size while the screen is open.
internal sealed class SaveScreenLayout
{
    private Action<FhSaveUi, EventArgs>? _layOut;

    public bool Install()
    {
        _layOut = typeof(FhSaveUi).GetMethod("post_open", BindingFlags.Instance | BindingFlags.NonPublic)
                                 ?.CreateDelegate<Action<FhSaveUi, EventArgs>>();
        return _layOut != null;
    }

    public void Refresh()
    {
        // Bot: A minimised window has no size to lay out for.
        if (_layOut == null || FhApi.Gui.display_size is not { X: > 0, Y: > 0 }) return;

        foreach (FhModuleContext context in FhApi.Mods.get_modules())
        {
            if (context.Module is FhSaveUi saveScreen) _layOut(saveScreen, EventArgs.Empty);
        }
    }
}
