#pragma once

#include "CoreMinimal.h"

// Bot: A field effect definition key's text form: 16 lowercase hex digits, as the FFX Proxies import
// labels it and the ReplacementMap stores it.
namespace FFXFieldEffectDefinition
{
    inline FString ToText(uint64 Definition)
    {
        return FString::Printf(TEXT("%016llx"), Definition);
    }

    inline bool TryParse(const FString& Text, uint64& OutDefinition)
    {
        constexpr int32 DigitCount = 16;
        if (Text.Len() != DigitCount) return false;

        uint64 Value = 0;
        for (const TCHAR Digit : Text)
        {
            uint64 Nibble;
            if      (Digit >= TEXT('0') && Digit <= TEXT('9')) Nibble = Digit - TEXT('0');
            else if (Digit >= TEXT('a') && Digit <= TEXT('f')) Nibble = Digit - TEXT('a') + 10;
            else if (Digit >= TEXT('A') && Digit <= TEXT('F')) Nibble = Digit - TEXT('A') + 10;
            else return false;

            Value = (Value << 4) | Nibble;
        }

        OutDefinition = Value;
        return true;
    }
}
