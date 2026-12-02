#pragma once

#include "CoreMinimal.h"

#include <string>
#include <unordered_map>
#include <unordered_set>

/** Bot: Where the game's exported engine API landed inside this executable, read from the table package.ps1 writes beside it. */
class FGameSymbolTable
{
public:
    using FNameSet = std::unordered_set<std::string>;

    /** Bot: Keeps only the names in Wanted; false if the table can't be read. */
    bool Load(const FString& TablePath, const FNameSet& Wanted);

    void* Find(const std::string& MangledName) const;

private:
    std::unordered_map<std::string, uint64> OffsetByName;
};
