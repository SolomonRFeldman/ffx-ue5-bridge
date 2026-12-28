#include "GameState/FFXVariableListeners.h"

#include "GameState/FFXSaveVariables.h"

FDelegateHandle FFFXVariableListeners::Add(const TArray<uint8>& Save, int32 Offset, EFFXVariableType Type, const UObject* Owner, FHandler Handler)
{
    FListener& Added = Listeners.AddDefaulted_GetRef();
    Added.Handle = FDelegateHandle(FDelegateHandle::GenerateNewHandle);
    Added.Owner = Owner;
    Added.Offset = Offset;
    Added.Type = Type;
    Added.Value = FFXSaveVariables::Read(Save, Offset, Type);
    Added.Handler = MakeShared<const FHandler>(MoveTemp(Handler));
    return Added.Handle;
}

void FFFXVariableListeners::Remove(FDelegateHandle Handle)
{
    Listeners.RemoveAll([Handle](const FListener& Each) { return Each.Handle == Handle; });
}

const FFFXVariableListeners::FListener* FFFXVariableListeners::Find(FDelegateHandle Handle) const
{
    return Listeners.FindByPredicate([Handle](const FListener& Each) { return Each.Handle == Handle; });
}

void FFFXVariableListeners::Follow(const TArray<uint8>& Save, bool bTell)
{
    struct FChange
    {
        FDelegateHandle Handle;
        int32 Value;
        int32 PreviousValue;
    };

    Listeners.RemoveAll([](const FListener& Each) { return !Each.Owner.IsValid(); });

    TArray<FChange> Changes;
    for (FListener& Each : Listeners)
    {
        const int32 Value = FFXSaveVariables::Read(Save, Each.Offset, Each.Type);
        if (Value != Each.Value) Changes.Add({ Each.Handle, Value, Each.Value });
        Each.Value = Value;
    }
    if (!bTell) return;

    for (const FChange& Change : Changes)
    {
        const FListener* Told = Find(Change.Handle);
        if (!Told || !Told->Owner.IsValid()) continue;

        const TSharedPtr<const FHandler> Handler = Told->Handler;
        (*Handler)(Change.Value, Change.PreviousValue);
    }
}
