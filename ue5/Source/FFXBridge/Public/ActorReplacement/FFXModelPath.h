#pragma once

#include "CoreMinimal.h"

// Bot: FFX character model path <-> model id. An id is kind << 12 | number, and the path is
// chr/<kind folder>/<letter><number, 3 digits>: 0x212B is chr/npc/n299. Kinds are FFX's own:
// FUN_00829c90 maps kind -> folder and FUN_00829d80 letter -> kind, for "chr/data/%s/%c%03d".
namespace FFXModelPath
{
    struct FKind
    {
        uint16       Id;
        const TCHAR* Folder;
        TCHAR        Letter;
        const TCHAR* Label;
    };

    inline constexpr FKind Kinds[] = {
        { 0, TEXT("pc"),  TEXT('c'), TEXT("Party") },
        { 1, TEXT("mon"), TEXT('m'), TEXT("Monsters") },
        { 2, TEXT("npc"), TEXT('n'), TEXT("NPCs") },
        { 3, TEXT("sum"), TEXT('s'), TEXT("Aeons") },
        { 4, TEXT("wep"), TEXT('w'), TEXT("Weapons") },
        { 5, TEXT("obj"), TEXT('f'), TEXT("Objects") },
        { 6, TEXT("skl"), TEXT('k'), TEXT("Skeletons") },
    };

    inline constexpr uint16 WeaponKind = 4;

    inline constexpr uint16 KindOf(uint16 ModelId) { return ModelId >> 12; }

    // Bot: From the last part of its path, such as c001.
    inline const FKind* FromName(const FString& Name, uint16& OutModelId)
    {
        const FString Digits = Name.RightChop(1);
        if (Name.Len() != 4 || !Digits.IsNumeric()) return nullptr;

        for (const FKind& Kind : Kinds)
        {
            if (Name[0] != Kind.Letter) continue;

            OutModelId = static_cast<uint16>(Kind.Id << 12 | FCString::Atoi(*Digits));
            return &Kind;
        }
        return nullptr;
    }

    inline bool ToModelId(const FString& Path, uint16& OutModelId)
    {
        TArray<FString> Parts;
        if (Path.ParseIntoArray(Parts, TEXT("/")) != 3 || Parts[0] != TEXT("chr")) return false;

        const FKind* Kind = FromName(Parts[2], OutModelId);
        return Kind && Parts[1] == Kind->Folder;
    }

    inline bool ToPath(uint16 ModelId, FString& OutPath)
    {
        for (const FKind& Kind : Kinds)
        {
            if (Kind.Id != KindOf(ModelId)) continue;

            OutPath = FString::Printf(TEXT("chr/%s/%c%03d"), Kind.Folder, Kind.Letter, ModelId & 0xFFF);
            return true;
        }
        return false;
    }

    // Bot: The model's path for messages, or its raw id when it is of no known kind.
    inline FString Describe(uint16 ModelId)
    {
        FString Path;
        return ToPath(ModelId, Path) ? Path : FString::Printf(TEXT("model 0x%04X"), ModelId);
    }
}
