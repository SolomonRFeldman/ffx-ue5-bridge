#include "CharacterSource/FFXSourceDefaultProfile.h"

#if WITH_EDITOR

#include "CharacterAnimation/SkeletonProfiles/FFXDollSkeletonProfile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidSkeletonProfile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"

namespace
{
    // Bot: w054 and w055 lack the dolls' shared joint numbering.
    const TCHAR* const DollModels[] = { TEXT("chr/wep/w051"), TEXT("chr/wep/w052"), TEXT("chr/wep/w053"), TEXT("chr/wep/w056") };

    const TCHAR* const HumanoidKinds[] = { TEXT("chr/pc/"), TEXT("chr/npc/") };

    // Bot: Monsters and shared skeletons the Humanoid labeller labels.
    const TCHAR* const HumanoidModels[] = {
        TEXT("chr/mon/m112"), TEXT("chr/mon/m124"), TEXT("chr/mon/m134"), TEXT("chr/mon/m135"), TEXT("chr/mon/m141"), TEXT("chr/mon/m188"),
        TEXT("chr/mon/m197"), TEXT("chr/mon/m198"), TEXT("chr/mon/m199"), TEXT("chr/mon/m200"), TEXT("chr/mon/m213"), TEXT("chr/mon/m222"),
        TEXT("chr/mon/m248"), TEXT("chr/mon/m249"), TEXT("chr/mon/m250"), TEXT("chr/mon/m312"),
        TEXT("chr/skl/k001"), TEXT("chr/skl/k003"), TEXT("chr/skl/k005"), TEXT("chr/skl/k006"), TEXT("chr/skl/k012"), TEXT("chr/skl/k016"),
        TEXT("chr/skl/k101"), TEXT("chr/skl/k102"), TEXT("chr/skl/k103"), TEXT("chr/skl/k104"), TEXT("chr/skl/k112"), TEXT("chr/skl/k113"),
        TEXT("chr/skl/k114"), TEXT("chr/skl/k202"), TEXT("chr/skl/k203"), TEXT("chr/skl/k204"), TEXT("chr/skl/k301"), TEXT("chr/skl/k304"),
        TEXT("chr/skl/k401"), TEXT("chr/skl/k402"), TEXT("chr/skl/k501"), TEXT("chr/skl/k502"), TEXT("chr/skl/k504"), TEXT("chr/skl/k505"),
        TEXT("chr/skl/k998"),
    };

    // Bot: Party and NPC models the Humanoid labeller fails on.
    const TCHAR* const UnlabelledModels[] = { TEXT("chr/pc/c999"), TEXT("chr/npc/n250"), TEXT("chr/npc/n297") };

    bool IsAnyOf(const FString& ModelPath, TConstArrayView<const TCHAR*> Models)
    {
        return Models.ContainsByPredicate([&ModelPath](const TCHAR* Model) { return ModelPath == Model; });
    }
}

TSubclassOf<UFFXSkeletonProfile> FFXSourceDefaultProfile::For(const FString& ModelPath)
{
    if (IsAnyOf(ModelPath, DollModels)) return UFFXDollSkeletonProfile::StaticClass();
    if (IsAnyOf(ModelPath, UnlabelledModels)) return UFFXVanillaSkeletonProfile::StaticClass();

    const bool bHumanoidKind = TConstArrayView<const TCHAR*>(HumanoidKinds).ContainsByPredicate([&ModelPath](const TCHAR* Kind) { return ModelPath.StartsWith(Kind); });
    if (bHumanoidKind || IsAnyOf(ModelPath, HumanoidModels)) return UFFXHumanoidSkeletonProfile::StaticClass();
    return UFFXVanillaSkeletonProfile::StaticClass();
}

#endif
