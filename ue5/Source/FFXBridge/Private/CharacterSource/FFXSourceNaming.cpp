#include "CharacterSource/FFXSourceNaming.h"

#if WITH_EDITOR

#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Motion/FFXMotionBankKey.h"
#include "Misc/Paths.h"

bool FFFXSourceModel::FromPath(const FString& Path, FFFXSourceModel& Out)
{
    uint16 ModelId = 0;
    if (!FFXModelPath::ToModelId(Path, ModelId)) return false;

    Out.Path    = Path;
    Out.Kind    = FPaths::GetCleanFilename(FPaths::GetPath(Path));
    Out.Number  = FPaths::GetCleanFilename(Path);
    Out.ModelId = ModelId;
    Out.Folder  = FString(FFXSourceNaming::Root) / Out.Kind / Out.Number;
    return true;
}

bool FFFXSourceModel::FromFolder(const FString& Folder, FFFXSourceModel& Out)
{
    FString Relative = Folder;
    if (!Relative.RemoveFromStart(FString(FFXSourceNaming::Root) + TEXT("/"))) return false;
    return FromPath(TEXT("chr/") + Relative, Out) && Out.Folder == Folder;
}

FString FFXSourceNaming::BankFolder(const FString& BankKey)
{
    const FString Bank = BankKey.Mid(FFXMotionBankKey::OwnerPrefixLength);

    if (Bank == TEXT("g0"))     return TEXT("Field");
    if (Bank == TEXT("g1"))     return TEXT("Battle");
    if (Bank == TEXT("regmot")) return TEXT("Resident");
    if (Bank.StartsWith(TEXT("g")) && Bank.Mid(1).IsNumeric()) return TEXT("Group") + Bank.Mid(1);

    FString Room, Group;
    if (Bank.StartsWith(TEXT("room")) && Bank.Mid(4).Split(TEXT("_emg"), &Room, &Group))
    {
        return FString::Printf(TEXT("Events/Room%s_Group%s"), *Room, *Group);
    }

    return Bank;
}

FString FFXSourceNaming::ClipName(const FFFXSourceModel& Model, const FString& MotionName, int32 ClipIndex)
{
    if (MotionName.IsEmpty()) return FString::Printf(TEXT("AS_%s_clip%d"), *Model.Number, ClipIndex);

    FString Motion = MotionName;
    Motion.RemoveFromStart(Model.Number + TEXT("_"));
    return FString::Printf(TEXT("AS_%s_%s"), *Model.Number, *Motion);
}

#endif
