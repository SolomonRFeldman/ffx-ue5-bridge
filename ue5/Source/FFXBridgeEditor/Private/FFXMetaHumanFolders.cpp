#include "FFXMetaHumanFolders.h"

#include "MetaHumanCharacter.h"
#include "Misc/PackageName.h"

bool FFXMetaHumanFolders::UseOwnMod(UMetaHumanCharacter& Character)
{
    const FString Mod = FPackageName::GetPackageMountPoint(Character.GetPackage()->GetName(), false).ToString();
    if (Mod == TEXT("/Game/")) return false;

    FMetaHumanCharacterAssemblySettings& Settings = Character.AssemblySettings;
    const auto Move = [&Character, &Mod](FString& Folder, const TCHAR* Default)
    {
        if (Folder != Default) return;
        Character.MarkPackageDirty();
        Folder = Mod + FString(Default).RightChop(FCString::Strlen(TEXT("/Game/")));
    };
    Move(Settings.RootDirectory.Path, ProjectRoot);
    Move(Settings.CommonDirectory.Path, ProjectCommon);
    return true;
}
