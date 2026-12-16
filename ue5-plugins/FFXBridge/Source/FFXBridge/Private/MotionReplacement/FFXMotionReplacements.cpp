#include "MotionReplacement/FFXMotionReplacements.h"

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
}

void FFXMotionReplacements::Gather()
{
    const TMap<FMotionInRoom, TSoftObjectPtr<UAnimSequence>> Previous = MoveTemp(AnimationByMotion);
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
            if (!IAssetRegistry::GetChecked().GetAssetByObjectPath(Row.Animation.ToSoftObjectPath()).IsValid())
            {
                UE_LOG(LogTemp, Error, TEXT("[motions] %s: %s's animation '%s' doesn't exist"), *SetName, *Row.Motion, *Row.Animation.ToString());
                continue;
            }
            const FMotionInRoom Motion(MotionId, Row.Room);
            if (AnimationByMotion.Contains(Motion)) continue;

            AnimationByMotion.Add(Motion, Row.Animation);
            if (Previous.FindRef(Motion) != Row.Animation)
            {
                UE_LOG(LogTemp, Display, TEXT("[motions] %s plays %s (%s)"), *Row.Describe(), *Row.Animation.ToString(), *SetName);
            }
        }
    }
}

TSoftObjectPtr<UAnimSequence> FFXMotionReplacements::Find(int32 MotionId, const FString& BankKey) const
{
    const TSoftObjectPtr<UAnimSequence>* InRoom = AnimationByMotion.Find(FMotionInRoom(MotionId, FFXMotionKey::RoomOf(BankKey)));
    return InRoom ? *InRoom : AnimationByMotion.FindRef(FMotionInRoom(MotionId, FFXMotionKey::NoRoom));
}
