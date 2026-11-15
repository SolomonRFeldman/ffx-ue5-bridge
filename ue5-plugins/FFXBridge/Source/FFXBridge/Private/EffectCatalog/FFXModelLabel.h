#pragma once

#include "CoreMinimal.h"

// Bot: A readable label for an FFX model name from Dump FFX's catalog: "chr_savesphere001" -> "Save sphere",
// "chr_warp149" -> "Warp". File names are the developers' own; a few common ones get plain words. A name that isn't a
// file name (an NPC's "n355", an unnamed "0x5001") is kept as it is.
namespace FFXModelLabel
{
    inline FString Of(const FString& Model)
    {
        static const TPair<const TCHAR*, const TCHAR*> Plain[] = {
            { TEXT("savesphere"), TEXT("Save sphere") },
            { TEXT("takarabox"),  TEXT("Treasure chest") },
        };

        FString Name = Model;
        if (!Name.RemoveFromStart(TEXT("chr_"), ESearchCase::CaseSensitive)) return Model;

        while (!Name.IsEmpty() && (FChar::IsDigit(Name[Name.Len() - 1]) || Name[Name.Len() - 1] == TEXT('_'))) Name.LeftChopInline(1);
        for (const TPair<const TCHAR*, const TCHAR*>& Word : Plain)
        {
            if (Name.StartsWith(Word.Key, ESearchCase::CaseSensitive)) return Word.Value;
        }

        Name.ReplaceCharInline(TEXT('_'), TEXT(' '));
        if (!Name.IsEmpty()) Name[0] = FChar::ToUpper(Name[0]);
        return Name.IsEmpty() ? Model : Name;
    }
}
