#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "FFXMetaHumanAuthoring.generated.h"

class FFFXMetaHumanSkeleton;

// Bot: Sets MetaHuman Creator up for mods: a character builds into its own mod and on the project's skeleton.
UCLASS()
class UFFXMetaHumanAuthoring : public UEditorSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    void OnOpening(UObject* Asset) const;

    TSharedPtr<FFFXMetaHumanSkeleton> Skeleton;
    FDelegateHandle Opening;
};
