#include "CharacterAnimation/Transport/FFXActorSkeletonMirror.h"

#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/Transport/FFXModelFile.h"
#include "Misc/Parse.h"

FFXActorSkeletonMirror::FFXActorSkeletonMirror(UFFXChannelSubsystem& Channels)
    : Store(Channels.ReceiveStore<FFFXModelFile>(TEXT("ffx.skeletons")))
{
    Store.Changed().AddRaw(this, &FFXActorSkeletonMirror::MarkChanged);
}

FFXActorSkeletonMirror::~FFXActorSkeletonMirror()
{
    Store.Changed().RemoveAll(this);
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
