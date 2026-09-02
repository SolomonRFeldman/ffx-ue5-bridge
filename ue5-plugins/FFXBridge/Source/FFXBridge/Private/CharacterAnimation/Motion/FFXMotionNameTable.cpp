#include "CharacterAnimation/Motion/FFXMotionNameTable.h"

#include "Misc/FileHelper.h"

bool FFFXMotionNameTable::Load(const FString& Path, FString& Error)
{
    TArray<FString> Lines;
    if (!FFileHelper::LoadFileToStringArray(Lines, *Path))
    {
        Error = FString::Printf(TEXT("cannot read %s; run Dump Actors while the game is open"), *Path);
        return false;
    }

    NameById.Reset();
    for (const FString& Line : Lines)
    {
        if (Line.IsEmpty()) continue;

        FString Id, Name;
        Line.Split(TEXT("\t"), &Id, &Name);
        NameById.Add(static_cast<int32>(FParse::HexNumber(*Id.Mid(2))), Name);
    }
    return true;
}

FString FFFXMotionNameTable::Find(int32 GlobalMotionId) const
{
    const FString* Name = NameById.Find(GlobalMotionId);
    return Name ? *Name : FString();
}

