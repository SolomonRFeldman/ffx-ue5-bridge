using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads FFX's treasures (kernel takara), by the number a script gives one with, as FUN_00799420 does.
internal static unsafe class Treasures
{
    private const nint TreasuresRva = 0xD35FF4;
    private const nint GearRva      = 0xD35FFC;

    private const byte Item    = 2;
    private const byte Gear    = 5;
    private const byte KeyItem = 10;

    private const int GilStep      = 100;
    private const int KeyItemIndex = 0xFFF;

    public static TreasureRecord Read(int number)
    {
        Treasure* treasure = (Treasure*)Row(TreasuresRva, number);
        return treasure->kind switch
        {
            Item => new TreasureRecord(FfxTreasureKind.Item, treasure->item_id,
                CommandTables.Read(CommandTable.Items, treasure->item_id).Name, treasure->quantity, OfferedGearRecord.None),
            KeyItem => new TreasureRecord(FfxTreasureKind.KeyItem, treasure->item_id,
                FfxMenuText.Label(FfxCall.MsImportantName.fnptr!((uint)(treasure->item_id & KeyItemIndex))), 1, OfferedGearRecord.None),
            Gear => OfGear(OfferedGear.Of(*(UnownedEquipment*)Row(GearRva, treasure->item_id))),
            _ => new TreasureRecord(FfxTreasureKind.Gil, 0, "", treasure->quantity * GilStep, OfferedGearRecord.None),
        };
    }

    private static TreasureRecord OfGear(OfferedGearRecord gear) => new(FfxTreasureKind.Gear, 0, gear.Name, 1, gear);

    private static nint Row(nint tableRva, int number) => FfxCall.MsGetExcelData.fnptr!(number, FhUtil.get_at<nint>(tableRva), null);
}
