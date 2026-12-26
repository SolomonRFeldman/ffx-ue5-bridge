#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSuppressionSubsystem.generated.h"

// Bot: A shape of a level or model, by a part of its cluster's path; every shape there when Shape is empty.
USTRUCT()
struct FFFXSuppressedShape
{
    GENERATED_BODY()

    UPROPERTY() FString Cluster;
    UPROPERTY() FString Shape;
};

// Bot: Field effects of one room, by their fp entries.
USTRUCT()
struct FFFXSuppressedFieldEffects
{
    GENERATED_BODY()

    UPROPERTY() FString Level;
    UPROPERTY() TArray<uint16> Entries;
};

// Bot: The channel ffx.suppression, by the names of the mod's Suppression.cs: what of FFX's own UE5 leaves out. Spells are
// magic ids, battle effects FFXBattleEffectKey rule keys.
USTRUCT()
struct FFFXSuppression
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXSuppressedShape> Shapes;
    UPROPERTY() TArray<FFFXSuppressedFieldEffects> FieldEffects;
    UPROPERTY() TArray<int32> Spells;
    UPROPERTY() TArray<int32> BattleEffects;
};

// Bot: Tells FFX what UFFXReplacementSubsystem leaves out, from the start of play and as it changes.
UCLASS()
class UFFXSuppressionSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    void Send();

    TFFXStateSender<FFFXSuppression> Sender;
};
