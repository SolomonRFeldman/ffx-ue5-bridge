#include "GameSymbolTable.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

#include <cstdlib>
#include <fstream>

bool FGameSymbolTable::Load(const FString& TablePath, const FNameSet& Wanted)
{
    std::ifstream Table(*TablePath);
    if (!Table)
    {
        return false;
    }

    // Bot: One "<offset hex>\t<module>\t<mangled name>" line per symbol; the module column is for the SDK tools.
    std::string Line;
    while (std::getline(Table, Line))
    {
        const size_t FirstTab = Line.find('\t');
        const size_t SecondTab = FirstTab == std::string::npos ? std::string::npos : Line.find('\t', FirstTab + 1);
        if (SecondTab == std::string::npos)
        {
            continue;
        }
        std::string Name = Line.substr(SecondTab + 1);
        if (Wanted.count(Name))
        {
            OffsetByName.emplace(std::move(Name), std::strtoull(Line.c_str(), nullptr, 16));
        }
    }
    return true;
}

void* FGameSymbolTable::Find(const std::string& MangledName) const
{
    const auto Found = OffsetByName.find(MangledName);
    return Found == OffsetByName.end() ? nullptr : reinterpret_cast<uint8*>(GetModuleHandleW(nullptr)) + Found->second;
}
