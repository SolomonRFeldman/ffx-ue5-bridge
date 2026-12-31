#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "FFXActorListener.generated.h"

class AActor;

// Bot: A Blueprint node that runs an output each time something happens to the FFX actor a stand-in is spawned for, until the
// stand-in goes.
UCLASS(Abstract, MinimalAPI)
class UFFXActorListener : public UBlueprintAsyncActionBase
{
    GENERATED_BODY()

public:
    virtual void Activate() override;

protected:
    template <typename T>
    static T* Make(AActor* StandIn)
    {
        T* Listener = NewObject<T>();
        Listener->ListenedFor = StandIn;
        return Listener;
    }

    // Bot: Starts hearing the node's event, with handlers bound to this object.
    virtual void Listen(UWorld& World, AActor& Heard);

private:
    UFUNCTION()
    void OnStandInGone(AActor* Actor, EEndPlayReason::Type Reason);

    UPROPERTY(Transient)
    TObjectPtr<AActor> ListenedFor;
};
