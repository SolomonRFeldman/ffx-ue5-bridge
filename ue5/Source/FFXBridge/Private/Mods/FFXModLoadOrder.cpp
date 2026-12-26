#include "Mods/FFXModLoadOrder.h"

#include "GameLaunch/FFXInstall.h"
#include "GameLaunch/FFXInstallLocator.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/SoftObjectPath.h"

FFXModLoadOrder FFXModLoadOrder::Read()
{
    FFXModLoadOrder LoadOrder;

    TArray<FString> Lines;
    FFileHelper::LoadFileToStringArray(Lines, *FilePath());
    for (FString& Line : Lines)
    {
        Line.TrimStartAndEndInline();
        if (!Line.IsEmpty()) LoadOrder.Mods.Add(Line);
    }
    return LoadOrder;
}

bool FFXModLoadOrder::Write(const TArray<FString>& Mods)
{
    return FFileHelper::SaveStringArrayToFile(Mods, *FilePath());
}

FString FFXModLoadOrder::ModsDirectory()
{
#if WITH_EDITOR
    return FPaths::ProjectModsDir();
#else
    static const FString Directory = FFXInstallLocator::Locate().ModsDirectory();
    return Directory;
#endif
}

FString FFXModLoadOrder::FilePath()
{
    return FPaths::Combine(ModsDirectory(), TEXT("loadorder"));
}

TArray<FString> FFXModLoadOrder::Roots() const
{
    TArray<FString> Roots{ ProjectRoot };
    Roots.Append(Mods);
    return Roots;
}

TOptional<int32> FFXModLoadOrder::PriorityOfMod(const FString& Mod) const
{
    const int32 Index = Mods.IndexOfByPredicate([&Mod](const FString& Listed) { return Listed.Equals(Mod, ESearchCase::IgnoreCase); });
    if (Index == INDEX_NONE) return {};
    return ProjectPriority + 1 + Index;
}

TOptional<int32> FFXModLoadOrder::PriorityOfPackage(const FString& PackageName) const
{
    const FString Root = MountRootOf(PackageName);
    if (Root.Equals(ProjectRoot, ESearchCase::IgnoreCase)) return ProjectPriority;
    return PriorityOfMod(Root);
}

void FFXModLoadOrder::ReportUnlisted(const FString& PackageName, const FString& Kind)
{
    static TSet<FString> Reported;

    const FString Mod = MountRootOf(PackageName);
    bool bReported = false;
    Reported.Add(Mod / Kind, &bReported);
    if (bReported) return;

    UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [mods] '%s' ships %s (%s) but is not listed in %s; they are ignored."), *Mod, *Kind, *PackageName, *FilePath());
}

FString FFXModLoadOrder::MountRootOf(const FString& PackageName)
{
    FString Root = PackageName.RightChop(1);
    int32 Slash = INDEX_NONE;
    if (Root.FindChar(TEXT('/'), Slash)) Root.LeftInline(Slash);
    return Root;
}

FString FFXModLoadOrder::MountRootOf(const FSoftObjectPath& Path)
{
    return MountRootOf(Path.GetLongPackageName());
}

bool FFXModLoadOrder::IsInRoot(const FSoftObjectPath& Path, const FString& Root)
{
    return MountRootOf(Path).Equals(Root, ESearchCase::IgnoreCase);
}

FString FFXModLoadOrder::LabelOf(const FString& Root)
{
    return Root.Equals(ProjectRoot, ESearchCase::IgnoreCase) ? FString(TEXT("Project")) : Root;
}
