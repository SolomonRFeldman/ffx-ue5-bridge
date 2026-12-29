#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXMotionReadout.generated.h"

class APlayerController;
class FFFXMotionNameTable;
class UCanvas;

// Bot: Writes the motion and frame each FFX actor plays over it while ffx.ShowMotions is on, with the animation replacing it.
UCLASS()
class UFFXMotionReadout : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    void Draw(UCanvas* Canvas, APlayerController* PlayerController);
    // Bot: Fahrenheit's name for the motion, from Dump FFX; empty without a dump.
    FString NameOf(int32 MotionId);

    FDelegateHandle DrawHandle;
    TSharedPtr<FFFXMotionNameTable> Names;
};
