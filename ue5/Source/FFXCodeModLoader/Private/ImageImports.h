#pragma once

#include "CoreMinimal.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

/** Bot: Walks the import table of a DLL mapped in memory, as Windows loaded it or as an image resource. */
class FImageImports
{
public:
    explicit FImageImports(const void* ImageBase);

    /** Bot: Visitor(const char* DllName, const char* FunctionName, ULONGLONG& Slot); imports by ordinal are skipped. */
    template<typename FVisitor>
    void ForEach(FVisitor&& Visitor) const
    {
        const IMAGE_DATA_DIRECTORY& Directory = Headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (Directory.Size == 0)
        {
            return;
        }
        for (const auto* Descriptor = At<IMAGE_IMPORT_DESCRIPTOR>(Directory.VirtualAddress); Descriptor->Name; ++Descriptor)
        {
            const char* DllName = At<char>(Descriptor->Name);
            const auto* Lookup = At<IMAGE_THUNK_DATA64>(Descriptor->OriginalFirstThunk);
            auto* Slot = At<IMAGE_THUNK_DATA64>(Descriptor->FirstThunk);
            for (; Lookup->u1.AddressOfData; ++Lookup, ++Slot)
            {
                if (!IMAGE_SNAP_BY_ORDINAL64(Lookup->u1.Ordinal))
                {
                    Visitor(DllName, At<IMAGE_IMPORT_BY_NAME>(static_cast<uint32>(Lookup->u1.AddressOfData))->Name, Slot->u1.Function);
                }
            }
        }
    }

    /** Bot: Makes the import address table writable for the duration of Edit(); false, without calling Edit(), if it can't. */
    template<typename FEdit>
    bool WithWritableAddressTable(FEdit&& Edit) const
    {
        const IMAGE_DATA_DIRECTORY& Table = Headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT];
        void* TableStart = At<uint8>(Table.VirtualAddress);
        DWORD Previous = 0;
        if (Table.Size == 0 || !VirtualProtect(TableStart, Table.Size, PAGE_READWRITE, &Previous))
        {
            return false;
        }
        Edit();
        VirtualProtect(TableStart, Table.Size, Previous, &Previous);
        return true;
    }

private:
    template<typename T>
    T* At(uint32 Rva) const { return reinterpret_cast<T*>(Base + Rva); }

    uint8* Base;
    const IMAGE_NT_HEADERS64* Headers;
};
