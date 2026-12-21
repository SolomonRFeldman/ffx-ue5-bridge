#include "Effects/FFXBattleCharacterLayout.h"

namespace
{
    constexpr int32 CharacterInvolved    = 0;
    constexpr int32 CharacterWeapon      = 2;
    constexpr int32 CharacterElements    = 4;
    constexpr int32 CharacterFlying      = 5;
    constexpr int32 CharacterGround      = 6;
    constexpr int32 CharacterParticipant = 8;
    constexpr int32 CharacterBody        = CharacterParticipant + FFXBattleParticipantLayout::Stride;
    constexpr int32 CharacterHasHome     = CharacterBody + 16;
    constexpr int32 CharacterKilledBy    = CharacterHasHome + 1;
    constexpr int32 CharacterOverkilled  = CharacterHasHome + 2;
    constexpr int32 CharacterHome        = CharacterHasHome + 4;

    constexpr int32 CharacterHitCount = 0;
    constexpr int32 CharacterHits     = 4;
}

void FFXBattleCharacterLayout::ReadAll(const FFXEffectChannelReader& Reader, int32 At, TArray<FFFXBattleCharacterRecord>& Out)
{
    Out.SetNum(CharacterCount);
    for (int32 Chr = 0; Chr < CharacterCount; ++Chr)
    {
        const int32 Entry = At + Chr * Stride;
        FFFXBattleCharacterRecord& Character = Out[Chr];
        Character.bInvolved = Reader.ReadAt<uint8>(Entry + CharacterInvolved) != 0;
        if (!Character.bInvolved) continue;

        Character.WeaponModel    = Reader.ReadAt<uint16>(Entry + CharacterWeapon);
        Character.WeaponElements = Reader.ReadAt<uint8>(Entry + CharacterElements);
        Character.bFlying        = Reader.ReadAt<uint8>(Entry + CharacterFlying) != 0;
        Character.Ground         = Reader.ReadAt<int8>(Entry + CharacterGround);
        FFXBattleParticipantLayout::Read(Reader.BytesAt(Entry + CharacterParticipant), Character.Participant);
        Character.Height         = Reader.ReadAt<float>(Entry + CharacterBody + 0);
        Character.Width          = Reader.ReadAt<float>(Entry + CharacterBody + 4);
        Character.SizeScale      = Reader.ReadAt<float>(Entry + CharacterBody + 8);
        Character.HoverHeight    = Reader.ReadAt<float>(Entry + CharacterBody + 12);
        Character.bHasHome       = Reader.ReadAt<uint8>(Entry + CharacterHasHome) != 0;
        Character.KilledBy       = Reader.ReadAt<uint8>(Entry + CharacterKilledBy);
        Character.bOverkilled    = Reader.ReadAt<uint8>(Entry + CharacterOverkilled) != 0;
        Character.Home           = FVector(Reader.ReadAt<float>(Entry + CharacterHome + 0), Reader.ReadAt<float>(Entry + CharacterHome + 4),
                                           Reader.ReadAt<float>(Entry + CharacterHome + 8));
    }
}

void FFXEffectHitLayout::Read(const FFXEffectChannelReader& Reader, int32 At, uint32& OutCount, FFFXEffectHitRecords& Out)
{
    OutCount = Reader.ReadAt<uint32>(At + CharacterHitCount);
    Out.Reset();
    for (uint32 Number = OutCount > MaxHits ? OutCount - MaxHits : 0; Number < OutCount; ++Number)
    {
        const int32 Slot = At + CharacterHits + static_cast<int32>(Number % MaxHits) * HitStride;
        FFFXEffectHitRecord& Hit = Out.AddDefaulted_GetRef();
        Hit.Number     = Number;
        Hit.Target     = Reader.ReadAt<uint8>(Slot + 0);
        Hit.Outcome    = Reader.ReadAt<int8>(Slot + 1);
        Hit.DamageMask = Reader.ReadAt<uint16>(Slot + 2);
        Hit.Hp         = Reader.ReadAt<int32>(Slot + 4);
        Hit.Mp         = Reader.ReadAt<int32>(Slot + 8);
        Hit.Ctb        = Reader.ReadAt<int32>(Slot + 12);
    }
}
