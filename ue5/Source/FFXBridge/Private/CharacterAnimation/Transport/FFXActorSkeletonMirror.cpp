#include "CharacterAnimation/Transport/FFXActorSkeletonMirror.h"

#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/Transport/FFXModelFile.h"
#include "Misc/Parse.h"

const TCHAR* const FFXActorSkeletonMirror::StoreName = TEXT("ffx.skeletons");

FFXActorSkeletonMirror::EResult FFXActorSkeletonMirror::FindSkeleton(UFFXChannelSubsystem& Channels, uint16 ModelId, FFFXModelSkeleton& Out, FString& Error)
{
    const FString Key = FString::Printf(TEXT("%04X"), ModelId);

    FFFXModelFile File;
    if (!Channels.GetStored(StoreName, Key, File)) return EResult::NotMirrored;

    return FFFXSkeletonFile::ParseSkeleton(File.Bytes, FString::Printf(TEXT("skeleton %s"), *Key), Out, Error) ? EResult::Found : EResult::Invalid;
}

TArray<uint16> FFXActorSkeletonMirror::TakeUnloaded(UFFXChannelSubsystem& Channels)
{
    TArray<uint16> Unloaded;
    for (const FString& Key : Store.Follow(Channels).Left) Unloaded.Add(static_cast<uint16>(FParse::HexNumber(*Key)));
    return Unloaded;
}
