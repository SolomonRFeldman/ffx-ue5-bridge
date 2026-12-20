#include "Levels/FFXRoomLevelNaming.h"

#if WITH_EDITOR

#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXSceneIdentity.h"

FString FFXRoomLevelNaming::AreaName(const FString& AreaCode)
{
    static const TMap<FString, FString> Names = {
        { TEXT("titl"), TEXT("Title") },
        { TEXT("znkd"), TEXT("Zanarkand") },
        { TEXT("dome"), TEXT("ZanarkandDome") },
        { TEXT("bsil"), TEXT("Besaid") },
        { TEXT("bsyt"), TEXT("Besaid") },
        { TEXT("bsmm"), TEXT("Besaid") },
        { TEXT("bsvr"), TEXT("Besaid") },
        { TEXT("klyt"), TEXT("Kilika") },
        { TEXT("klmm"), TEXT("Kilika") },
        { TEXT("luca"), TEXT("Luca") },
        { TEXT("bltz"), TEXT("Blitzball") },
        { TEXT("mihn"), TEXT("MiihenHighroad") },
        { TEXT("guad"), TEXT("Guadosalam") },
        { TEXT("kami"), TEXT("ThunderPlains") },
        { TEXT("maca"), TEXT("Macalania") },
        { TEXT("mcfr"), TEXT("Macalania") },
        { TEXT("mcyt"), TEXT("Macalania") },
        { TEXT("bika"), TEXT("Bikanel") },
        { TEXT("nagi"), TEXT("CalmLands") },
        { TEXT("hiku"), TEXT("Airship") },
        { TEXT("omeg"), TEXT("OmegaRuins") },
        { TEXT("sins"), TEXT("Sin") },
    };
    const FString* Found = Names.Find(AreaCode);
    return Found ? *Found : AreaCode;
}

FString FFXRoomLevelNaming::PackageName(const FString& MountRoot, const FString& FFXLevelName)
{
    FString AreaCode, Folder;
    if (!FFXSceneIdentityReader::ParseAreaAndFolder(FFXLevelName, AreaCode, Folder))
        return FString();

    const FString Area = AreaName(AreaCode);
    const FString Directory = FFXRoomLevelDiscovery::LevelsFolderOf(MountRoot) / Area;
    const bool bBattle = FFXLevelName.StartsWith(TEXT("btlmap/"));
    return (bBattle ? Directory / TEXT("Battle") : Directory) / FString::Printf(TEXT("%s_%s"), *Area, *Folder);
}

#endif
