#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: A model the source library can mount, in its kind folder (/Game/FFXSource/mon/m001).
struct FFFXSourceModel
{
    // Bot: chr/mon/m001; Kind is mon; Number is m001, the prefix FFX's motion names carry.
    FString Path;
    FString Kind;
    FString Number;
    FString Folder;
    uint16  ModelId = 0;

    static bool FromPath(const FString& Path, FFFXSourceModel& Out);

    // Bot: The model whose library folder Folder is (/Game/FFXSource/mon/m001).
    static bool FromFolder(const FString& Folder, FFFXSourceModel& Out);
};

// Bot: Where the FFX source library puts each generated asset, e.g. /Game/FFXSource/pc/c002/Battle/AS_c002_turn_left.
namespace FFXSourceNaming
{
    inline const TCHAR* Root = TEXT("/Game/FFXSource");

    inline FString ObjectPath(const FString& Folder, const FString& Asset) { return Folder / Asset + TEXT(".") + Asset; }

    // Bot: A bank key's folder: m0002_g1 -> Battle, m0002_g0 -> Field, other model groups -> Group<n>,
    // m0002_regmot -> Resident, m0002_room19_emg0 -> Events/Room19_Group0.
    FString BankFolder(const FString& BankKey);

    // Bot: AS_c002_turn_left for motion c002_turn_left; AS_m001_clip104 when no named motion plays clip 104.
    FString ClipName(const FFFXSourceModel& Model, const FString& MotionName, int32 ClipIndex);
}

#endif
