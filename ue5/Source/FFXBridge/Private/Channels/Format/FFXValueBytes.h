#pragma once

#include "CoreMinimal.h"

// Bot: Reads what the mod's ValueWriter.cs packed. Past the end every read gives zeros, and IsWhole says so.
class FFFXValueReader
{
public:
    explicit FFFXValueReader(TConstArrayView<uint8> InBytes) : At(InBytes.GetData()), End(InBytes.GetData() + InBytes.Num()) {}

    bool IsWhole() const { return bWhole; }
    FString GetProblem() const { return Problem.IsEmpty() ? FString(TEXT("a value is shorter than its fields")) : Problem; }

    // Bot: For bytes that are all there, but hold what can't be read.
    void Refuse(const FString& InProblem)
    {
        bWhole = false;
        Problem = InProblem;
    }

    // Bot: Null when fewer than Size bytes are left.
    const uint8* Take(int64 Size)
    {
        if (Size < 0 || Size > End - At)
        {
            bWhole = false;
            At = End;
            return nullptr;
        }
        const uint8* Taken = At;
        At += Size;
        return Taken;
    }

    template <typename T>
    T Number()
    {
        T Value = {};
        if (const uint8* Bytes = Take(sizeof(T))) FMemory::Memcpy(&Value, Bytes, sizeof(T));
        return Value;
    }

    // Bot: Every element takes a byte at least, so a count can't pass what is left.
    int32 Count()
    {
        const int32 Elements = Number<int32>();
        if (Elements >= 0 && Elements <= End - At) return Elements;
        bWhole = false;
        return 0;
    }

    FString Text()
    {
        const int32 Length = Number<int32>();
        const uint8* Bytes = Take(Length);
        return Bytes ? FString(FUtf8StringView(reinterpret_cast<const UTF8CHAR*>(Bytes), Length)) : FString();
    }

private:
    const uint8* At;
    const uint8* End;
    bool bWhole = true;
    FString Problem;
};

// Bot: Packs values for the mod's ValueReader.cs.
class FFFXValueWriter
{
public:
    template <typename T>
    void Number(T Value) { Bytes.Append(reinterpret_cast<const uint8*>(&Value), sizeof(T)); }

    void Text(const FString& Value)
    {
        const FTCHARToUTF8 Utf8(*Value, Value.Len());
        Number(Utf8.Length());
        Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
    }

    TArray<uint8> Bytes;
};
