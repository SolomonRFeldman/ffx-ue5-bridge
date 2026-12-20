using System.Collections.Generic;

namespace FfxUe5;

// Bot: One MGRP file: what FFX registers it as, and where it lies on disc.
internal readonly record struct MotionBankFile(MotionBankIdentity Identity, int Module, int Index);

// Bot: Every MGRP file in the game, by the identity FFX registers it under: each model's own groups, each room's event
// motion groups (FUN_0082a6e0: file room * 0x12 + 3 + n of the room module) and the resident regmot (FUN_0079ccf0).
internal static class MotionBankFiles
{
    private const int RoomModule           = 0xC;
    private const int FilesPerRoom         = 0x12;
    private const int FirstEventGroupFile  = 3;
    private const int EventGroupsPerRoom   = 15;
    private const int ResidentModule       = 0x2E;
    private const int ResidentFile         = 0;

    // Bot: Empty while FFX has not loaded its model tables yet.
    public static List<MotionBankFile> All()
    {
        List<MotionBankFile> files = new();
        for (int kind = 0; kind < ModelFileTable.KindCount; kind++)
        {
            foreach (ushort modelId in ModelFileTable.ModelIds(kind))
            {
                for (int group = 0; group < ModelFileTable.GroupCount; group++)
                {
                    (int module, int index) = ModelFileTable.MotionFileOf(modelId, group);
                    files.Add(new(new MotionBankIdentity(MotionBankKind.ModelOwned, (short)group, modelId, 0), module, index));
                }
            }
        }
        if (files.Count == 0) return files;

        int rooms = CdFiles.FileCount(RoomModule) / FilesPerRoom;
        for (int room = 0; room < rooms; room++)
        {
            for (int group = 0; group < EventGroupsPerRoom; group++)
            {
                files.Add(new(new MotionBankIdentity(MotionBankKind.RoomEventGroup, (short)group, 0, (ushort)room),
                              RoomModule, room * FilesPerRoom + FirstEventGroupFile + group));
            }
        }

        files.Add(new(new MotionBankIdentity(MotionBankKind.Resident, 0, 0, 0), ResidentModule, ResidentFile));
        return files;
    }
}
