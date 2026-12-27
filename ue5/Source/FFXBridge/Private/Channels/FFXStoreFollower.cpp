#include "Channels/FFXStoreFollower.h"

#include "Channels/FFXChannelSubsystem.h"

FFFXStoreFollower::FChanges FFFXStoreFollower::Follow(UFFXChannelSubsystem& Channels)
{
    FChanges Changes;
    for (auto Known = Versions.CreateIterator(); Known; ++Known)
    {
        if (Channels.GetStoredVersion(Name, Known.Key()) == Known.Value()) continue;
        Changes.Left.Add(Known.Key());
        Known.RemoveCurrent();
    }
    for (FString& Key : Channels.GetStoredKeys(Name))
    {
        if (Versions.Contains(Key)) continue;
        Versions.Add(Key, Channels.GetStoredVersion(Name, Key));
        Changes.Arrived.Add(MoveTemp(Key));
    }
    return Changes;
}
