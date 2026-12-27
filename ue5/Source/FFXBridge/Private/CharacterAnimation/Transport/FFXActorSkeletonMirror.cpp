#include "CharacterAnimation/Transport/FFXActorSkeletonMirror.h"

#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/Transport/FFXModelFile.h"
#include "Misc/Parse.h"

FFXActorSkeletonMirror::FFXActorSkeletonMirror(UFFXChannelSubsystem& Channels)
    : Store(Channels.ReceiveStore<FFFXModelFile>(TEXT("ffx.skeletons")))
{
    Subscription = Store.Changed(&Channels, [this](const FString& Key) { MarkChanged(Key); });
}

FFXActorSkeletonMirror::~FFXActorSkeletonMirror()
{
    Store.Unsubscribe(Subscription);
}

FFXActorSkeletonMirror::EResult FFXActorSkeletonMirror::FindSkeleton(uint16 ModelId, FFFXModelSkeleton& Out, FString& Error) const
{
    const FString Key = FString::Printf(TEXT("%04X"), ModelId);

    FFFXModelFile File;
    if (!Store.TryGet(Key, File)) return EResult::NotMirrored;

    return FFFXSkeletonFile::ParseSkeleton(File.Bytes, FString::Printf(TEXT("skeleton %s"), *Key), Out, Error) ? EResult::Found : EResult::Invalid;
}

void FFXActorSkeletonMirror::MarkChanged(const FString& Key)
{
    Changed.Add(static_cast<uint16>(FParse::HexNumber(*Key)));
}
