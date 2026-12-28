using System;
using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: One command FFX has loaded: its id, its data, its name and its description.
internal readonly unsafe struct LoadedCommand(int id, CommandTable table, Command* data, string name, string description)
{
    public int          Id    { get; } = id;
    public CommandTable Table { get; } = table;
    public Command*     Data  { get; } = data;
    public string       Name  { get; } = name;
    public string       Description { get; } = description;
}

// Bot: A kernel command file FFX loads (FUN_00781d40) into the pointer MsGetComData reads for one command id kind
// (the id's top nibble): item (0x2000 + index), command (0x3000), monmagic1 (0x4000) and monmagic2 (0x6000).
internal sealed record CommandTable(string File, int Kind, nint PointerRva)
{
    public static readonly CommandTable Items     = new("item", 0x2, 0xD2A940);
    public static readonly CommandTable Commands  = new("command", 0x3, 0xD2A92C);
    public static readonly CommandTable Monster1  = new("monmagic1", 0x4, 0xD2A930);
    public static readonly CommandTable Monster2  = new("monmagic2", 0x6, 0xD2A934);

    public static readonly CommandTable[] WithSpells = [Items, Commands, Monster1, Monster2];
    public static readonly CommandTable[] OfMonsters = [Monster1, Monster2];
}

// Bot: Reads FFX's loaded command files through MsGetComData, which also gives each command's text base.
internal static unsafe class CommandTables
{
    private const int KindShift = 12;
    private const int IndexMask = 0xFFF;

    public static bool Contains(CommandTable table, int commandId)
    {
        if (commandId >> KindShift != table.Kind) return false;

        int index = commandId & IndexMask;
        foreach (ExcelHeader header in ExcelHeaders.Of(Container(table)))
            if (index >= header.index_first && index <= header.index_last) return true;
        return false;
    }

    public static List<LoadedCommand> All(CommandTable table)
    {
        var commands = new List<LoadedCommand>();
        foreach (ExcelHeader header in ExcelHeaders.Of(Container(table)))
        {
            for (int index = header.index_first; index <= header.index_last; index++)
                commands.Add(Read(table, table.Kind << KindShift | index));
        }
        return commands;
    }

    public static LoadedCommand Read(CommandTable table, int commandId)
    {
        byte* textBase = null;
        Command* command = FfxCall.MsGetComData.fnptr!(commandId, &textBase);
        if (command == null || textBase == null) throw new InvalidOperationException($"FFX has no data for {table.File} command 0x{commandId:X4}");
        return new LoadedCommand(commandId, table, command,
            FfxMenuText.Label(textBase + command->name.standard.text_offset), FfxMenuText.Lines(textBase + command->desc.standard.text_offset));
    }

    private static byte* Container(CommandTable table)
    {
        byte* container = (byte*)FhUtil.get_at<nint>(table.PointerRva);
        if (container == null) throw new InvalidOperationException($"FFX has not loaded its {table.File} commands at 0x{table.PointerRva:X}");
        return container;
    }
}
