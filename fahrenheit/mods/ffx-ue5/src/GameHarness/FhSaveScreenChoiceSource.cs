using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;

using Fahrenheit;
using Fahrenheit.Gui;

namespace FfxUe5;

// Bot: Reads Fahrenheit's ImGui save and load screen, which replaces FFX's own while Fahrenheit's save system is on.
// Its rows are public through FhApi.Saves; its cursor and window are protected fields of FhSaveUiBase, read here by
// reflection since Fahrenheit exposes no accessor for them. The screen moves its cursor on the render thread and this
// reads it on the game thread, so a read can pair a new window with the old cursor for one tick.
internal sealed class FhSaveScreenChoiceSource
{
    // Bot: FhSaveUiBase.UiMode and UiFocus values.
    private const int ModeSaveList  = 0;
    private const int ModeSetChange = 1;
    private const int FocusActiveSet = 1;

    // Bot: FhSaveUiBase.UiPopupType and UiPopupChoice values. Types below ConfirmLoad only show a message.
    private const int PopupConfirmLoad = 2;
    private const int PopupYes         = 1;

    // Bot: Fahrenheit loads every game's save UI and shows the game's own unless its settings pick another.
    private const string FfxSaveUiType = "Fahrenheit.Runtime.Gui.FhSaveUiX";

    private const BindingFlags Protected = BindingFlags.Instance | BindingFlags.NonPublic;

    private FhSaveUi?     _ui;
    private FieldInfo?    _mode;
    private FieldInfo?    _focus;
    private FieldInfo?    _saves;
    private FieldInfo?    _sets;
    private FieldInfo?    _setNames;
    private FieldInfo?    _popupShown;
    private FieldInfo?    _popupType;
    private FieldInfo?    _popupChoice;
    private FieldInfo?    _popupMessage;
    private PropertyInfo? _acceptsInput;

    public void Install(FhLogger logger)
    {
        _ui = FhApi.Mods.get_modules().Select(m => m.Module).OfType<FhSaveUi>()
                   .SingleOrDefault(ui => ui.GetType().FullName == FfxSaveUiType);
        if (_ui == null)
        {
            logger.Error($"[game-harness] {FfxSaveUiType} isn't loaded: menu_choice won't cover Fahrenheit's save screen");
            return;
        }

        Type type     = _ui.GetType();
        _mode         = type.GetField("mode", Protected);
        _focus        = type.GetField("focus", Protected);
        _saves        = type.GetField("scrollable_saves", Protected);
        _sets         = type.GetField("scrollable_sets", Protected);
        _setNames     = type.GetField("set_list", Protected);
        _popupShown   = type.GetField("popup_shown", Protected);
        _popupType    = type.GetField("popup_current", Protected);
        _popupChoice  = type.GetField("popup_choice", Protected);
        _popupMessage = type.GetField("popup_message", Protected);
        _acceptsInput = type.GetProperty("should_handle_input", Protected);

        if (_mode == null || _focus == null || _saves == null || _sets == null || _setNames == null || _acceptsInput == null
            || _popupShown == null || _popupType == null || _popupChoice == null || _popupMessage == null)
        {
            logger.Error($"[game-harness] {type.FullName} lacks FhSaveUiBase's fields: menu_choice won't cover Fahrenheit's save screen");
            _ui = null;
        }
    }

    public MenuChoice? Read()
    {
        if (_ui == null
            || !FhApi.Saves.impl_get_system_mode(out FhSaveSystemMode? systemMode)
            || systemMode is FhSaveSystemMode.NULL
            || !(bool)_acceptsInput!.GetValue(_ui)!)
            return null;

        if ((bool)_popupShown!.GetValue(_ui)!) return ReadPopup();

        return Convert.ToInt32(_mode!.GetValue(_ui)) switch
        {
            ModeSaveList  => ReadSaveList(),
            ModeSetChange => ReadSetList(),
            _             => null,
        };
    }

    // Bot: A confirmation draws Yes left of No. A message has nothing to pick, so it is its own only option, which confirm closes.
    private MenuChoice ReadPopup()
    {
        if (Convert.ToInt32(_popupType!.GetValue(_ui)) < PopupConfirmLoad)
            return new MenuChoice((byte)MenuWindow.SaveConfirm, 0, [(string)_popupMessage!.GetValue(_ui)!]);

        bool onYes = Convert.ToInt32(_popupChoice!.GetValue(_ui)) == PopupYes;
        return new MenuChoice((byte)MenuWindow.SaveConfirm, (byte)(onYes ? 0 : 1),
                              [FhApi.Localization.localize("Fahrenheit.yes"), FhApi.Localization.localize("Fahrenheit.no")]);
    }

    // Bot: The Change Set button sits above the rows and Up from the first row reaches it, so it leads the options.
    private MenuChoice ReadSaveList()
    {
        string[] options = [Localized("set_list.change_set"), .. SaveRows()];
        bool onChangeSet = Convert.ToInt32(_focus!.GetValue(_ui)) == FocusActiveSet;
        int  cursor      = onChangeSet ? 0 : 1 + ((SteppedScrollable)_saves!.GetValue(_ui)!).hovered;

        return new MenuChoice((byte)MenuWindow.SaveList, (byte)cursor, options);
    }

    private MenuChoice ReadSetList()
    {
        var setNames = (List<string>)_setNames!.GetValue(_ui)!;
        int cursor   = ((SteppedScrollable)_sets!.GetValue(_ui)!).hovered;

        return new MenuChoice((byte)MenuWindow.SaveList, (byte)cursor, setNames.ToArray());
    }

    private static string[] SaveRows()
    {
        int count = FhApi.Saves.sets_get_active().count_ui_data;
        return Enumerable.Range(0, count)
                         .Select(i => FhApi.Saves.ui_get_data(i, out FhSaveUiData? save) ? RowLabel(save) : "")
                         .ToArray();
    }

    // Bot: Slot 0 is the autosave when loading and the New Save Data placeholder when saving.
    private static string RowLabel(FhSaveUiData save)
    {
        if (save.slot == 0 && FhApi.Saves.impl_get_system_mode(out FhSaveSystemMode? mode) && mode is FhSaveSystemMode.SAVE)
            return Localized("details.new_save_data");

        string slot = save.slot == 0 ? Localized("details.autosave") : save.slot_str;
        return $"{slot}: {UntilNul(save.location)} | {save.create_time.ToString(@"yyyy\/M\/d H\:mm\:ss")} | {save.play_time}";
    }

    // Bot: Fahrenheit decodes the location from its fixed-size buffer, padding included.
    private static string UntilNul(string text)
    {
        int end = text.IndexOf('\0');
        return end < 0 ? text : text[..end];
    }

    private static string Localized(string key) => FhApi.Localization.localize($"{typeof(FhSaveUi)}.{key}");
}
