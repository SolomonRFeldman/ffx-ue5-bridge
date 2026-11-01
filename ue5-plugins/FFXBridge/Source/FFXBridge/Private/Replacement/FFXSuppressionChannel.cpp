#include "Replacement/FFXSuppressionChannel.h"

namespace
{
    constexpr int32 SnapshotHeaderSize = 8;
    constexpr int32 DefinitionCountSize = 4;
    constexpr int32 DefinitionSize = 8;
    constexpr int32 MaxFieldEffectDefinitions =
        (FFXSuppressionChannel::ChannelSize - SnapshotHeaderSize - DefinitionCountSize) / DefinitionSize;
}

bool FFXSuppressionChannel::Publish(const TArray<TPair<FString, FString>>& Shapes, const TArray<uint64>& FieldEffectDefinitions)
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

    const int32 ShapeLimit = ChannelSize - DefinitionCountSize - DefinitionCount * DefinitionSize;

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

    Version += 2;
    Channel.WriteUInt32(0, Version);
    return true;
}
