#pragma once

#include "CoreMinimal.h"

// Bot: Which party member each of FFX's chr/wep models belongs to: their weapons, which FFX hangs on their model point 14,
// and their armor, which it hangs on point 15 (the equipped armor's model id, FUN_007abb70). Every one hangs off its
// owner's battle model, chr/pc/c001 (Tidus) to chr/pc/c007 (Rikku). Fixed game data (weapons from the kernel w_name
// table, read by the mod's WeaponLookReader.cs; armor from the saves' equipment), held here for resolving stand-ins
// without FFX.
namespace FFXWeaponOwners
{
    // Bot: How a replaced owner shows the model: realized on the stand-in, or hidden, for armor that wraps FFX's forearm
    // and so fits no other body. A stand-in that claims the model itself wins either way.
    enum class EOwnedLook : uint8
    {
        Realized,
        Hidden,
    };

    struct FOwnedRange
    {
        uint16 FirstModel;
        uint16 LastModel;
        uint16 OwnerModel;
        EOwnedLook Look;
    };

    inline constexpr FOwnedRange OwnedRanges[] = {
        { 0x4001, 0x4007, 0x0001, EOwnedLook::Realized }, // Bot: Tidus
        { 0x400B, 0x4010, 0x0002, EOwnedLook::Realized }, // Bot: Yuna
        { 0x4015, 0x4019, 0x0003, EOwnedLook::Realized }, // Bot: Auron
        { 0x401F, 0x4024, 0x0004, EOwnedLook::Realized }, // Bot: Kimahri
        { 0x4029, 0x402E, 0x0005, EOwnedLook::Realized }, // Bot: Wakka
        { 0x4033, 0x4038, 0x0006, EOwnedLook::Realized }, // Bot: Lulu
        { 0x403D, 0x4041, 0x0007, EOwnedLook::Realized }, // Bot: Rikku
        { 0x4042, 0x4046, 0x0001, EOwnedLook::Realized }, // Bot: Tidus's armor, w066-w070
        { 0x4047, 0x404B, 0x0002, EOwnedLook::Realized }, // Bot: Yuna's armor, w071-w075
        { 0x404C, 0x404F, 0x0003, EOwnedLook::Hidden   }, // Bot: Auron's armor, w076-w079
        { 0x4050, 0x4054, 0x0004, EOwnedLook::Realized }, // Bot: Kimahri's armor, w080-w084
        { 0x4055, 0x4059, 0x0005, EOwnedLook::Hidden   }, // Bot: Wakka's armor, w085-w089
        { 0x405A, 0x405E, 0x0006, EOwnedLook::Realized }, // Bot: Lulu's armor, w090-w094
        { 0x405F, 0x4062, 0x0007, EOwnedLook::Realized }, // Bot: Rikku's armor, w095-w098
    };
}
