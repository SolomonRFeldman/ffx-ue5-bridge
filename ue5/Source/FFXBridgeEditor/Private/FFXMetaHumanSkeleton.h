#pragma once

#include "CoreMinimal.h"
#include "Subsystem/MetaHumanCharacterBuild.h"

class USkeleton;

// Bot: Puts every MetaHuman that MetaHuman Creator builds on the project's skeleton, which has FFX's bones. Creator copies
// Epic's plain one beside the character's other shared files; this swaps it out before anything is saved.
class FFFXMetaHumanSkeleton : public IMetaHumanCharacterBuildExtender
{
public:
    virtual void SetCommonPath(const FString& InCommonFolderPath) override;
    virtual void PostDuplicateDependencies(const FString& AssetBuildPath, TNotNull<UMetaHumanInstance*> CharacterInstance) override;

private:
    static FString PathIn(const FString& CommonFolder);
    static void Discard(USkeleton& Skeleton);

    FString CommonFolder;
};
