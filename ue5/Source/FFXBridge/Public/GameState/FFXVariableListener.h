#pragma once

#include "CoreMinimal.h"
#include "Engine/CancellableAsyncAction.h"
#include "GameState/FFXStoryTypes.h"
#include "FFXVariableListener.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXVariableChanged, int32, Value, int32, PreviousValue);

// Bot: Blueprint's node for UFFXStorySubsystem::OnVariableChanged. The subsystem's listener keeps it alive.
UCLASS(MinimalAPI)
class UFFXVariableListener : public UCancellableAsyncAction
{
    GENERATED_BODY()

public:
    // Runs On Changed each time a variable of FFX's save changes, until this Blueprint is destroyed or the listener is cancelled.
    // Offset counts from the save's start, as for Get FFX Variable.
    UFUNCTION(BlueprintCallable, Category = "FFX|Story", meta = (BlueprintInternalUseOnly = "true", DefaultToSelf = "WorldContextObject", WorldContext = "WorldContextObject", DisplayName = "Listen For FFX Variable"))
    static UFFXVariableListener* ListenForFFXVariable(const UObject* WorldContextObject, int32 Offset, EFFXVariableType Type);

    virtual void Activate() override;
    virtual void Cancel() override;

    UPROPERTY(BlueprintAssignable)
    FFFXVariableChanged OnChanged;

private:
    TWeakObjectPtr<const UObject> Owner;
    int32 Offset = 0;
    EFFXVariableType Type = EFFXVariableType::UInt8;
    FDelegateHandle Listener;
};
