#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXStoryTypes.h"

// Bot: Who listens for which variable of FFX's save, and what each was last told.
class FFFXVariableListeners
{
public:
    using FHandler = TFunction<void(int32 Value, int32 PreviousValue)>;

    FDelegateHandle Add(const TArray<uint8>& Save, int32 Offset, EFFXVariableType Type, const UObject* Owner, FHandler Handler);
    void Remove(FDelegateHandle Handle);
    bool IsEmpty() const { return Listeners.IsEmpty(); }

    // Bot: Takes the save as it is now, and with bTell calls the handlers of what changed. A handler may add and remove listeners.
    void Follow(const TArray<uint8>& Save, bool bTell);

private:
    struct FListener
    {
        FDelegateHandle Handle;
        TWeakObjectPtr<const UObject> Owner;
        int32 Offset = 0;
        EFFXVariableType Type = EFFXVariableType::UInt8;
        int32 Value = 0;
        TSharedPtr<const FHandler> Handler;
    };

    const FListener* Find(FDelegateHandle Handle) const;

    TArray<FListener> Listeners;
};
