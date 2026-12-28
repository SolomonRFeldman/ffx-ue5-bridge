#include "GameState/FFXVariableListener.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXStorySubsystem.h"
#include "UObject/StrongObjectPtr.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXVariableListener)

namespace
{
    // Bot: Null in a world no game plays in.
    UFFXStorySubsystem* StoryOf(const UObject* WorldContextObject)
    {
        const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
        return World ? World->GetSubsystem<UFFXStorySubsystem>() : nullptr;
    }
}

UFFXVariableListener* UFFXVariableListener::ListenForFFXVariable(const UObject* WorldContextObject, int32 Offset, EFFXVariableType Type)
{
    UFFXVariableListener* Created = NewObject<UFFXVariableListener>();
    Created->Owner = WorldContextObject;
    Created->Offset = Offset;
    Created->Type = Type;
    return Created;
}

void UFFXVariableListener::Activate()
{
    UFFXStorySubsystem* Story = StoryOf(Owner.Get());
    if (!Story) return;

    Listener = Story->OnVariableChanged(Offset, Type, Owner.Get(), [KeptAlive = TStrongObjectPtr<UFFXVariableListener>(this)](int32 Value, int32 PreviousValue)
    {
        KeptAlive->OnChanged.Broadcast(Value, PreviousValue);
    });
}

void UFFXVariableListener::Cancel()
{
    if (UFFXStorySubsystem* Story = Owner.IsValid() ? StoryOf(Owner.Get()) : nullptr) Story->StopListening(Listener);
    Super::Cancel();
}
