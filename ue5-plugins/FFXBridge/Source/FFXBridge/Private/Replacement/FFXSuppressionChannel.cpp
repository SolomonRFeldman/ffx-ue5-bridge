#include "Replacement/FFXSuppressionChannel.h"

bool FFXSuppressionChannel::Publish(const TArray<TPair<FString, FString>>& Shapes)
{
    if (!Channel.IsOpen() && !Channel.Open(ChannelName, ChannelSize, true))
    {
        return false;
    }

    // Bot: The reader retries while the version is odd or changes under it, so writes need no lock.
    // Version stays even between publishes; odd only while a write is in progress.
    if (Version == 0) Version = (Channel.ReadUInt32(0) + 1) & ~1u;
    Channel.WriteUInt32(0, Version + 1);

    int32 Offset = 8;
    int32 Written = 0;

    for (const TPair<FString, FString>& Shape : Shapes)
    {
        const FTCHARToUTF8 Cluster(*Shape.Key);
        const FTCHARToUTF8 Name(*Shape.Value);

        const int32 Needed = 4 + Cluster.Length() + Name.Length();
        if (Offset + Needed > ChannelSize)
        {
            UE_LOG(LogTemp, Error,
                   TEXT("FFXBridge: [suppression] snapshot overflows the %d-byte channel at entry %d; truncated."),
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
    Version += 2;
    Channel.WriteUInt32(0, Version);
    return true;
}
