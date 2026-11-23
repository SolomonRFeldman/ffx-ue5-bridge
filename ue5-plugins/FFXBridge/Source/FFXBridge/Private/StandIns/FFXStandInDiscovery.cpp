#include "StandIns/FFXStandInDiscovery.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/BlueprintSupport.h"
#include "Misc/PackageName.h"
#include "Mods/FFXModLoadOrder.h"

TArray<FFXStandInAsset> FFXStandInDiscovery::Gather()
{
    const FFXModLoadOrder LoadOrder = FFXModLoadOrder::Read();

    FARFilter Filter;
    Filter.TagsAndValues.Add(FFXStandInSummary::Tag, TOptional<FString>());
    TArray<FAssetData> Assets;
    IAssetRegistry::GetChecked().GetAssets(Filter, Assets);

    TArray<FFXStandInAsset> StandIns;
    for (const FAssetData& Asset : Assets)
    {
        const FString PackageName = Asset.PackageName.ToString();
        const TOptional<int32> Priority = LoadOrder.PriorityOfPackage(PackageName);
        if (!Priority)
        {
            const FString Mod = FFXModLoadOrder::MountRootOf(PackageName);
            if (!ReportedUnlisted.Contains(Mod))
            {
                ReportedUnlisted.Add(Mod);
                UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [mods] '%s' ships stand-ins (%s) but is not listed in %s; they are ignored."),
                       *Mod, *PackageName, *FFXModLoadOrder::FilePath());
            }
            continue;
        }

        TOptional<FFXStandInSummary> Summary = FFXStandInSummary::Read(Asset);
        const FSoftObjectPath GeneratedClass = GeneratedClassOf(Asset);
        if (!Summary || !GeneratedClass.IsValid()) continue;

        FFXStandInAsset& StandIn = StandIns.AddDefaulted_GetRef();
        StandIn.Class    = TSoftClassPtr<AActor>(GeneratedClass);
        StandIn.Name     = Asset.AssetName.ToString();
        StandIn.Priority = *Priority;
        StandIn.Summary  = MoveTemp(*Summary);
    }

    StandIns.Sort([](const FFXStandInAsset& A, const FFXStandInAsset& B)
    {
        return A.Priority != B.Priority ? A.Priority > B.Priority : A.Class.ToString() < B.Class.ToString();
    });
    return StandIns;
}

FSoftObjectPath FFXStandInDiscovery::GeneratedClassOf(const FAssetData& Blueprint)
{
    const FString Path = FPackageName::ExportTextPathToObjectPath(Blueprint.GetTagValueRef<FString>(FBlueprintTags::GeneratedClassPath));
    return Path.IsEmpty() ? FSoftObjectPath() : FSoftObjectPath(Path);
}
