#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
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

    // Bot: Game thread: FFX's tick, how FFX ran the actor's cloth in it, and whether it holds the actor at another's point, as
    // a weapon in a hand. While FFX doesn't run the cloth, skinned points go back to the body's pose and the rest keep the
    // shape they last had on their bones, as FFX's do.
    void SetScene(int64 FfxTick, const FFFXActorCloth& InFfxCloth, bool bInAttached);

    // Bot: Any thread, on the posed model.
    void Evaluate(FPoseContext& Output);

private:
    TSharedRef<const FFFXClothModel> Model;
    FFFXClothSettings Settings;
    FFFXClothSolver Solver;

    FTransform ComponentToWorld;
    FFFXClothWeather Weather;

    // Bot: The cloth solves as FFX ticks, and in between shows the way from its last solve but one to its last.
    int64 SceneTick = 0;
    int64 Tick = 0;
    int32 PendingFrames = 0;
    double SecondsSinceTick = 0.0;

    FFFXActorCloth NextFfxCloth;
    FFFXActorCloth FfxCloth;
    bool bAttached = false;

    // Bot: Where FFX has the actor: at zero while attached.
    FVector ActorLocation = FVector::ZeroVector;

    // Bot: Each point's last turn against its parent bone's, where the next fit starts.
    TArray<FQuat> Turns;

    // Bot: While FFX isn't running the cloth, each point where it stopped, in its parent bone's space.
    TArray<FVector> Stopped;
};
