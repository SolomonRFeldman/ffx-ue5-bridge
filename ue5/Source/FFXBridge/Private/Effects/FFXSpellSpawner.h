#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectHits.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXEffectStandIn.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSpellSpawner.generated.h"

struct FFFXSpellCastRecord;

// Bot: The caster's number and which of its casts this is.
using FFFXCastKey = TPair<int32, int32>;

// Bot: Spawns each spell stand-in on every target with a model of the casts it claims in UFFXBattleSubsystem, retires it when the cast
// ends or something else claims it, and publishes the casts to UFFXEffectRegistry for the stand-ins' components.
UCLASS()
class UFFXSpellSpawner : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    // Bot: The cast and the target the stand-ins sit on.
    using FPlace = TPair<FFFXCastKey, int32>;

    void Follow(const FFFXSpellCastRecord& Cast, const FFFXEffectHandle& Effect, const FFFXEffectCharacter& Target, TSet<FPlace>& Present);

    TFFXLiveEffects<FFFXCastKey> Live;
    TFFXEffectHits<FFFXCastKey> Hits;
    TFFXEffectStandIns<FPlace> StandIns;
};
