#include "MotionReplacement/FFXMotionReplacements.h"

#include "Animation/AnimComposite.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "CharacterAnimation/Motion/FFXMotionKey.h"
#include "Mods/FFXModLoadOrder.h"
#include "MotionReplacement/FFXMotionSet.h"

namespace
{
    struct FRankedSet
    {
        FAssetData Asset;
        int32 Priority = 0;
    };

    // Bot: Highest priority first.
    TArray<FRankedSet> FindSets()
    {
        TArray<FAssetData> Assets;
        IAssetRegistry::GetChecked().GetAssetsByClass(UFFXMotionSet::StaticClass()->GetClassPathName(), Assets);

        const FFXModLoadOrder LoadOrder = FFXModLoadOrder::Read();
        TArray<FRankedSet> Sets;
        for (FAssetData& Asset : Assets)
        {
            const FString PackageName = Asset.PackageName.ToString();
            const TOptional<int32> Priority = LoadOrder.PriorityOfPackage(PackageName);
            if (Priority) Sets.Add({ MoveTemp(Asset), *Priority });
            else FFXModLoadOrder::ReportUnlisted(PackageName, TEXT("motion sets"));
        }

        Sets.Sort([](const FRankedSet& A, const FRankedSet& B)
        {
            return A.Priority != B.Priority ? A.Priority > B.Priority : A.Asset.PackageName.LexicalLess(B.Asset.PackageName);
        });
        return Sets;
    }

    // Bot: Invalid when it doesn't exist; one that was moved is found where it went.
    FAssetData FindAnimation(const FFFXMotionSetRow& Row)
    {
        IAssetRegistry& Registry = IAssetRegistry::GetChecked();
        return Registry.GetAssetByObjectPath(Registry.GetRedirectedObjectPath(Row.Animation.ToSoftObjectPath()));
    }

    // Bot: The kinds UE samples at any time they are asked for; a montage crashes on it.
    bool IsPlayable(const FAssetData& Animation)
    {
        return Animation.IsInstanceOf<UAnimSequence>() || Animation.IsInstanceOf<UAnimComposite>();
    }
}

void FFXMotionReplacements::Gather()
{
    const TMap<int32, TSoftObjectPtr<UAnimSequenceBase>> Previous = MoveTemp(AnimationByMotion);
    AnimationByMotion.Reset();

    for (const FRankedSet& Ranked : FindSets())
    {
        const FString SetName = Ranked.Asset.PackageName.ToString();
        const UFFXMotionSet* Set = Cast<UFFXMotionSet>(Ranked.Asset.GetAsset());
        if (!Set)
        {
            UE_LOG(LogTemp, Error, TEXT("[motions] %s doesn't load"), *SetName);
            continue;
        }

        for (const FFFXMotionSetRow& Row : Set->Rows)
        {
            int32 MotionId = 0;
            if (!FFXMotionKey::ToMotionId(Row.Motion, MotionId))
            {
                UE_LOG(LogTemp, Error, TEXT("[motions] %s: '%s' isn't an FFX motion, e.g. c001_1093"), *SetName, *Row.Motion);
                continue;
            }
            const FAssetData Animation = FindAnimation(Row);
            if (!Animation.IsValid())
            {
                UE_LOG(LogTemp, Error, TEXT("[motions] %s: %s's animation '%s' doesn't exist"), *SetName, *Row.Motion, *Row.Animation.ToString());
                continue;
            }
            if (!IsPlayable(Animation))
            {
                UE_LOG(LogTemp, Error, TEXT("[motions] %s: %s's animation '%s' is neither an Animation Sequence nor an Animation Composite"), *SetName, *Row.Motion, *Row.Animation.ToString());
                continue;
            }
            if (AnimationByMotion.Contains(MotionId)) continue;

            AnimationByMotion.Add(MotionId, Row.Animation);
            if (Previous.FindRef(MotionId) != Row.Animation)
            {
                UE_LOG(LogTemp, Display, TEXT("[motions] %s plays %s (%s)"), *Row.Motion, *Row.Animation.ToString(), *SetName);
            }
        }
    }
}
