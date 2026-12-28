#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXSphereGridTypes.h"
#include "Templates/PimplPtr.h"
#include "FFXSphereGridSubsystem.generated.h"

class FFFXSphereGridState;

// The sphere grid of the game being played: its nodes, who has activated them and where everyone stands. It answers while the
// grid is closed too.
UCLASS(MinimalAPI)
class UFFXSphereGridSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // The grid is on screen.
    UFUNCTION(BlueprintPure, Category = "FFX|Sphere Grid")
    FFXBRIDGE_API bool IsOpen() const;

    // Which one the player chose for this game.
    UFUNCTION(BlueprintPure, Category = "FFX|Sphere Grid")
    FFXBRIDGE_API EFFXSphereGrid GetGrid() const;

    // Every node. One's number is its place in this list.
    UFUNCTION(BlueprintPure, Category = "FFX|Sphere Grid")
    FFXBRIDGE_API const TArray<FFFXSphereNode>& GetNodes() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Sphere Grid")
    FFXBRIDGE_API const TArray<FFFXSphereNodeLink>& GetLinks() const;

    // The number of the node a character stands on. False for a character without a place on the grid, such as an aeon.
    UFUNCTION(BlueprintPure, Category = "FFX|Sphere Grid")
    FFXBRIDGE_API bool GetCurrentNode(int32 CharacterId, int32& NodeId) const;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Sphere Grid")
    FFFXSphereGridEvent OnOpened;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Sphere Grid")
    FFFXSphereGridEvent OnClosed;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Sphere Grid")
    FFFXSphereNodeEvent OnNodeActivated;

private:
    void RaiseOpen(bool bSameGame);
    void RaiseActivated(bool bSameGame);

    TPimplPtr<FFFXSphereGridState> State;
};
