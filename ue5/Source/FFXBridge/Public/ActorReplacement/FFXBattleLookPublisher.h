#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXBattleLookPublisher.generated.h"

// Bot: Hands FFX's look for each FFX actor (FFFXActorLookRecord) to every mesh of its stand-ins, as the Custom Primitive Data that
// MF_FFXBattleState reads. A material without the battle look nodes ignores it.
UCLASS()
class FFXBRIDGE_API UFFXBattleLookPublisher : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    // Bot: The Custom Primitive Data indices MF_FFXBattleState's vector parameters start at, four floats each. The
    // sweep height's x is VertexColourHeightNow, y VertexColourHeightGradient.
    static constexpr int32 ColourIndex             = 0;
    static constexpr int32 HsvScaleIndex           = 4;
    static constexpr int32 VertexColourOriginIndex = 8;
    static constexpr int32 VertexColourModifyIndex = 12;
    static constexpr int32 VertexColourHeightIndex = 16;

    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    void Publish();
    void Apply(AActor& StandIn, const FFFXActorLookRecord& Look);

    FDelegateHandle StandInsReadyHandle;
    TMap<TWeakObjectPtr<AActor>, FFFXActorLookRecord> Applied;
};
