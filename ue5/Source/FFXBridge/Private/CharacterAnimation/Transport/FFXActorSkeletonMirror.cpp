#include "CharacterAnimation/Transport/FFXActorSkeletonMirror.h"

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Misc/Parse.h"

namespace
{
    // Bot: The mod's ActorSkeletonMirror.StoreName.
    const TCHAR* SkeletonStoreName = TEXT("FFX_UE5_Skeletons");

    FString KeyFor(uint16 ModelId) { return FString::Printf(TEXT("%04X"), ModelId); }
}

FFXActorSkeletonMirror::FFXActorSkeletonMirror()
    : Store(SkeletonStoreName)
{
}

FFXActorSkeletonMirror::EResult FFXActorSkeletonMirror::FindSkeleton(uint16 ModelId, FFFXModelSkeleton& Out, FString& Error)
{
    const FString Key = KeyFor(ModelId);

    TArray<uint8> Payload;
    if (!Store.Copy(Key, Payload)) return EResult::NotMirrored;

    return FFFXSkeletonFile::ParseSkeleton(Payload, FString::Printf(TEXT("skeleton %s"), *Key), Out, Error) ? EResult::Found : EResult::Invalid;
}

TArray<uint16> FFXActorSkeletonMirror::TakeUnloaded()
{
    Store.Refresh();

    TArray<uint16> Unloaded;
    for (const FString& Key : Store.TakeLeft()) Unloaded.Add(static_cast<uint16>(FParse::HexNumber(*Key)));
    return Unloaded;
}
