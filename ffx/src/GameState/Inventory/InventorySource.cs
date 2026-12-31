using System.Collections.Generic;

using Fahrenheit.FFX;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads the party's gil, items and key items. FFX changes the save's at once, in a battle too.
internal static unsafe class InventorySource
{
    // Bot: FFX's own list ends here (FUN_00790550), though the save has room for more.
    private const int ItemPlaces = 112;
    private const int ItemKind   = 0x2;
    private const int KeyItems   = 128;

    public static InventoryRecord Read()
    {
        SaveData* save = Globals.save_data;

        List<HeldItemRecord> items = [];
        for (int place = 0; place < ItemPlaces; place++)
        {
            int id = save->inventory_ids[place];
            int count = save->inventory_counts[place];
            if (id >> 12 == ItemKind && count > 0) items.Add(new HeldItemRecord(id, count));
        }

        List<int> keyItems = [];
        for (int index = 0; index < KeyItems; index++)
            if (save->key_items.get(index)) keyItems.Add(KeyItemTable.IdKind | index);

        return new InventoryRecord((int)save->gil, items, keyItems);
    }
}
