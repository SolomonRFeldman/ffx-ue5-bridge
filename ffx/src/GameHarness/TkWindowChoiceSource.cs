using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads the shared popups of FFX's Tk menu windows: two-option confirm boxes and sideways lists. The window
// waiting on input is the one whose state function sits in its input state.
internal static unsafe class TkWindowChoiceSource
{
    // Bot: DAT_01840900, the pool FUN_008aa1a0 allocates from.
    private const nint OffsetPool  = 0x1440900;
    private const int  WindowCount = 32;

    // Bot: Confirm boxes, FUN_008e33d0 and FUN_008e45e0; both hold input in state 1, with option text pointers at +0x58 and +0x5C.
    private const nint ConfirmStateRva    = 0x4E2E20;
    private const nint AltConfirmStateRva = 0x4E3730;
    private const uint ConfirmInputState  = 1;
    private const int  ConfirmOptionCount = 2;
    private const int  ConfirmOptionsAt   = 0x58;

    // Bot: Lists, FUN_008e4790; FUN_008e3880 holds input in state 5 once scroll_delta finishes sliding the list in.
    // Each item is 0xC bytes from +0x58, its text pointer first.
    private const nint  ListStateRva   = 0x4E3880;
    private const uint  ListInputState = 5;
    private const short ListSlidIn     = 0x1000;
    private const int   ListItemsAt    = 0x58;
    private const int   ListItemStride = 0xC;

    private static readonly nint ConfirmState    = (nint)FhUtil.ptr_at<byte>(ConfirmStateRva);
    private static readonly nint AltConfirmState = (nint)FhUtil.ptr_at<byte>(AltConfirmStateRva);
    private static readonly nint ListState       = (nint)FhUtil.ptr_at<byte>(ListStateRva);

    public static MenuChoice? Read()
    {
        TkWindow* pool = FhUtil.ptr_at<TkWindow>(OffsetPool);
        for (int i = 0; i < WindowCount; i++)
        {
            TkWindow* window = pool + i;
            if (!window->is_active) continue;

            nint state = (nint)window->fn_state;
            if ((state == ConfirmState || state == AltConfirmState) && window->current_state == ConfirmInputState)
                return Choice(MenuWindow.TkConfirm, window, ConfirmOptionCount, ConfirmOptionsAt, sizeof(byte*));

            if (state == ListState && window->current_state == ListInputState && window->scroll_delta == ListSlidIn)
                return Choice(MenuWindow.TkList, window, window->num_items, ListItemsAt, ListItemStride);
        }
        return null;
    }

    private static MenuChoice Choice(MenuWindow kind, TkWindow* window, int count, int itemsAt, int stride)
    {
        var labels = new string[count];
        for (int i = 0; i < count; i++)
            labels[i] = FfxMenuText.Label(*(byte**)((byte*)window + itemsAt + i * stride));
        return new MenuChoice((byte)kind, (byte)window->selected_index, labels);
    }
}
