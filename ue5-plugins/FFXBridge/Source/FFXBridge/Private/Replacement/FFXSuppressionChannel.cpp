#include "Replacement/FFXSuppressionChannel.h"

namespace
{
    constexpr int32 SnapshotHeaderSize = 8;
    constexpr int32 DefinitionCountSize = 4;
    constexpr int32 DefinitionSize = 8;
    constexpr int32 IdCountSize = 4;
    constexpr int32 IdSize = 4;
    // Bot: Spells and battle effects get fixed shares, so field effect definitions can never crowd them out.
    constexpr int32 MaxSpellMagicIds = 1024;
    constexpr int32 MaxBattleEffectKeys = 1024;
    constexpr int32 MaxFieldEffectDefinitions =
        (FFXSuppressionChannel::ChannelSize - SnapshotHeaderSize - DefinitionCountSize
         - 2 * IdCountSize - (MaxSpellMagicIds + MaxBattleEffectKeys) * IdSize)
        / DefinitionSize;

    int32 CappedCount(const TArray<int32>& Ids, int32 Max, const TCHAR* What)
    {
        if (Ids.Num() <= Max) return Ids.Num();
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [suppression] %d %s overflow the channel; truncated to %d."), Ids.Num(), What, Max);
        return Max;
    }
}

bool FFXSuppressionChannel::Publish(const TArray<TPair<FString, FString>>& Shapes, const TArray<uint64>& FieldEffectDefinitions,
                                    const TArray<int32>& SpellMagicIds, const TArray<int32>& BattleEffectKeys)
{
    if (!Channel.IsOpen() && !Channel.Open(ChannelName, ChannelSize, true))
    {
        return false;
    }

    int32 DefinitionCount = FieldEffectDefinitions.Num();
    if (DefinitionCount > MaxFieldEffectDefinitions)
    {
        UE_LOG(LogTemp, Error,
               TEXT("FFXBridge: [suppression] %d field effect definitions overflow the %d-byte channel; truncated to %d."),
               DefinitionCount, ChannelSize, MaxFieldEffectDefinitions);
        DefinitionCount = MaxFieldEffectDefinitions;
    }

    const int32 MagicIdCount = CappedCount(SpellMagicIds, MaxSpellMagicIds, TEXT("spells"));
    const int32 EffNoCount   = CappedCount(BattleEffectKeys, MaxBattleEffectKeys, TEXT("battle effects"));

    const int32 ShapeLimit = ChannelSize - DefinitionCountSize - DefinitionCount * DefinitionSize
                           - 2 * IdCountSize - (MagicIdCount + EffNoCount) * IdSize;

    // Bot: The reader retries while the version is odd or changes under it, so writes need no lock.
    // Version stays even between publishes; odd only while a write is in progress.
    if (Version == 0) Version = (Channel.ReadUInt32(0) + 1) & ~1u;
    Channel.WriteUInt32(0, Version + 1);

    int32 Offset = SnapshotHeaderSize;
    int32 Written = 0;

    for (const TPair<FString, FString>& Shape : Shapes)
    {
        const FTCHARToUTF8 Cluster(*Shape.Key);
        const FTCHARToUTF8 Name(*Shape.Value);

        const int32 Needed = 4 + Cluster.Length() + Name.Length();
        if (Offset + Needed > ShapeLimit)
        {
            UE_LOG(LogTemp, Error,
                   TEXT("FFXBridge: [suppression] snapshot overflows the %d-byte channel at shape entry %d; truncated."),
                   ChannelSize, Written);
            break;
        }

        Channel.WriteUInt16(Offset, static_cast<uint16>(Cluster.Length()));
        Channel.WriteUInt16(Offset + 2, static_cast<uint16>(Name.Length()));
        Channel.WriteBytes(Offset + 4, reinterpret_cast<const uint8*>(Cluster.Get()), Cluster.Length());
        Channel.WriteBytes(Offset + 4 + Cluster.Length(),
                           reinterpret_cast<const uint8*>(Name.Get()), Name.Length());

        Offset += Needed;
        ++Written;
    }

    Channel.WriteUInt32(4, static_cast<uint32>(Written));

    Channel.WriteUInt32(Offset, static_cast<uint32>(DefinitionCount));
    Offset += DefinitionCountSize;
    for (int32 Index = 0; Index < DefinitionCount; ++Index)
    {
        Channel.WriteUInt64(Offset, FieldEffectDefinitions[Index]);
        Offset += DefinitionSize;
    }

    const auto WriteIds = [this, &Offset](const TArray<int32>& Ids, int32 Count)
    {
        Channel.WriteUInt32(Offset, static_cast<uint32>(Count));
        Offset += IdCountSize;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Channel.WriteUInt32(Offset, static_cast<uint32>(Ids[Index]));
            Offset += IdSize;
        }
    };
    WriteIds(SpellMagicIds, MagicIdCount);
    WriteIds(BattleEffectKeys, EffNoCount);

    Version += 2;
    Channel.WriteUInt32(0, Version);
    return true;
}
