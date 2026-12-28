#pragma once

#include "CoreMinimal.h"

// Bot: State with its details from FFX's tables filled in, worked out as it is asked for and kept until one of them changes.
template <typename TValue>
class TFFXFilledIn
{
public:
    // Bot: Revision goes up with each change of anything Fill reads.
    const TValue& Get(uint32 Revision, TFunctionRef<TValue()> Fill) const
    {
        if (!Value.IsSet() || ValueRevision != Revision)
        {
            ValueRevision = Revision;
            Value = Fill();
        }
        return Value.GetValue();
    }

private:
    mutable TOptional<TValue> Value;
    mutable uint32 ValueRevision = 0;
};
