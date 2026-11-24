#pragma once

#include "CoreMinimal.h"

// Bot: Which party member each weapon model belongs to, as FFX's weapon name table (kernel w_name, read by the mod's
// WeaponLookReader.cs) assigns them: every weapon model belongs to one party member and hangs off their battle model,
// chr/pc/c001 (Tidus) to chr/pc/c007 (Rikku). Fixed game data, so it is held here for resolving stand-ins without FFX.
namespace FFXWeaponOwners
{
    struct FOwnedRange
    {
        uint16 FirstWeapon;
        uint16 LastWeapon;
        uint16 OwnerModel;
    };

    inline constexpr FOwnedRange OwnedRanges[] = {
        { 0x4001, 0x4007, 0x0001 }, // Bot: Tidus
        { 0x400B, 0x4010, 0x0002 }, // Bot: Yuna
        { 0x4015, 0x4019, 0x0003 }, // Bot: Auron
        { 0x401F, 0x4024, 0x0004 }, // Bot: Kimahri
        { 0x4029, 0x402E, 0x0005 }, // Bot: Wakka
        { 0x4033, 0x4038, 0x0006 }, // Bot: Lulu
        { 0x403D, 0x4041, 0x0007 }, // Bot: Rikku
    };
}
