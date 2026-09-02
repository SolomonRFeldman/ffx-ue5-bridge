#pragma once

#include "CoreMinimal.h"

namespace FFXFxsk
{
    // Bot: Bounds-checked little-endian reads over an FXSK payload; any overrun marks the reader failed.
    struct FReader
    {
        const TArray<uint8>& Bytes;
        int64 Cursor = 0;
        bool  bOverrun = false;

        bool Has(int64 Count)
        {
            bOverrun |= Cursor + Count > Bytes.Num();
            return !bOverrun;
        }

        template <typename T>
        T Read()
        {
            T Value{};
            if (Has(sizeof(T))) FMemory::Memcpy(&Value, Bytes.GetData() + Cursor, sizeof(T));
            Cursor += sizeof(T);
            return Value;
        }

        FMatrix ReadMatrix()
        {
            FMatrix Value;
            for (int32 Row = 0; Row < 4; ++Row)
            {
                for (int32 Column = 0; Column < 4; ++Column) Value.M[Row][Column] = Read<float>();
            }
            return Value;
        }

        void Skip(int64 Count)
        {
            if (Has(Count)) Cursor += Count;
        }

        FString ReadString()
        {
            const uint16 Length = Read<uint16>();
            if (!Has(Length)) return FString();

            const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Bytes.GetData() + Cursor), Length);
            Cursor += Length;
            return FString(Converted.Length(), Converted.Get());
        }
    };
}
