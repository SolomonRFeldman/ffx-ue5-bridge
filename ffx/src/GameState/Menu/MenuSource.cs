using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads which of FFX's menus are open, the list holding the cursor and whether FFX shows its interface.
internal sealed class MenuSource(MenuLists lists)
{
    // Bot: DAT_01340824, set by FUN_008a9ca0 from a menu's first update to its last, all its screens included, and DAT_018408f8,
    // what was asked for: the main menu has nothing in the high half, where every other has its own bit.
    private const nint OffsetIsRunning = 0xF40824;
    private const nint OffsetRequest   = 0x14408F8;
    private const uint RequestKindMask = 0xFFFF0000;

    // Bot: The battle's results screen, which is the battle's own.
    private const uint ResultsRequest = 0x10000;

    // Bot: A byte of FFX's renderer that F5 flips: every call that draws the interface checks it.
    private const nint OffsetRenderer   = 0x8CB9D8;
    private const nint OffsetHudShown   = 0x10DCC;

    public MenuRecord Read()
    {
        MenuList list = lists.ReadSaveScreen() ?? lists.ReadOthers() ?? MenuList.None;
        return new MenuRecord(ReadOpen(list), list, IsHudShown());
    }

    private FfxMenu[] ReadOpen(MenuList list)
    {
        var open = new List<FfxMenu>();
        if (list.Kind == MenuListKind.Title) open.Add(FfxMenu.Title);
        if (ReadRunningMenu() is FfxMenu running) open.Add(running);
        if (lists.IsSaveScreenOpen) open.Add(FfxMenu.Save);
        if (BattleCommandWindow.IsAnyOpen) open.Add(FfxMenu.Battle);
        return open.ToArray();
    }

    private static FfxMenu? ReadRunningMenu()
    {
        if (FhUtil.get_at<int>(OffsetIsRunning) == 0) return null;

        return (FhUtil.get_at<uint>(OffsetRequest) & RequestKindMask) switch
        {
            0              => FfxMenu.Main,
            ResultsRequest => null,
            _              => FfxMenu.Other,
        };
    }

    private static unsafe bool IsHudShown()
    {
        byte* renderer = *FhUtil.ptr_at<nint>(OffsetRenderer) is var address and not 0 ? (byte*)address : null;
        return renderer != null && renderer[OffsetHudShown] != 0;
    }
}
