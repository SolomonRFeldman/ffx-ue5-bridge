#pragma once

#include "CoreMinimal.h"
#include "Realization/Cloth/FFXClothSolver.h"
#include "Realization/FFXClothSettings.h"

class USkeletalMeshComponent;
struct FFFXClothModel;
struct FPoseContext;

// Bot: Simulates a realized mesh's cloth on its posed skeleton and puts the result on the cloth's bones. One per
// component.
class FFFXClothRig
{
public:
    FFFXClothRig(TSharedRef<const FFFXClothModel> InModel, const FFFXClothSettings& InSettings);

    // Bot: Game thread, before the anim update.
    void PreUpdate(const USkeletalMeshComponent& Component, float DeltaSeconds);

    // Bot: Any thread, on the posed model.
    void Evaluate(FPoseContext& Output);

private:
    TSharedRef<const FFFXClothModel> Model;
    FFFXClothSettings Settings;
    FFFXClothSolver Solver;

    FTransform ComponentToWorld;
    FFFXClothWeather Weather;
    double PendingSeconds = 0.0;
};
