#include "CharacterAnimation/Transport/FFXMotionBankMirror.h"

namespace
{
    // Bot: The mod's MotionBankMirror.StoreName.
    const TCHAR* BankStoreName = TEXT("FFX_UE5_MotionBanks");

    constexpr uint32 FxmbMagic          = 0x424D5846; // 'FXMB'
    constexpr uint32 FxmbVersion        = 1;
    constexpr int32  FxmbHeaderSize     = 16;
    constexpr int32  FxmbClipHeaderSize = 8;
}

FFXMotionBankMirror::FFXMotionBankMirror()
    : Store(BankStoreName)
{
}

bool FFXMotionBankMirror::FindClipRecord(const FString& BankKey, int32 ClipIndex, TConstArrayView<uint8>& OutRecord, FString& Error)
{
    FBank* Bank = Banks.Find(BankKey);
    if (!Bank)
    {
        FBank Loaded;
        if (!Load(BankKey, Loaded, Error)) return false;
        Bank = &Banks.Add(BankKey, MoveTemp(Loaded));
    }

    const TPair<int32, int32>* Record = Bank->RecordByClip.Find(ClipIndex);
    if (!Record)
    {
        Error = FString::Printf(TEXT("bank %s holds no clip %d"), *BankKey, ClipIndex);
        return false;
    }

    OutRecord = TConstArrayView<uint8>(Bank->Payload.GetData() + Record->Key, Record->Value);
    return true;
}

TArray<FString> FFXMotionBankMirror::TakeUnloaded()
{
    Store.Refresh();

    TArray<FString> Unloaded = Store.TakeLeft();
    for (const FString& BankKey : Unloaded) Banks.Remove(BankKey);
    return Unloaded;
}

bool FFXMotionBankMirror::Load(const FString& BankKey, FBank& Out, FString& Error)
{
    if (!Store.Copy(BankKey, Out.Payload))
    {
        Error = FString::Printf(TEXT("bank %s is not loaded in FFX (not in %s)"), *BankKey, Store.GetName());
        return false;
    }

    const TArray<uint8>& Bytes = Out.Payload;
    auto Read = [&Bytes](int64 Offset) { int32 Value = 0; FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(Value)); return Value; };

    if (uint32(Read(0)) != FxmbMagic || uint32(Read(4)) != FxmbVersion)
    {
        Error = FString::Printf(TEXT("bank %s is not an FXMB v%u payload"), *BankKey, FxmbVersion);
        return false;
    }

    const int32 ClipCount = Read(12);
    int64 Cursor = FxmbHeaderSize;
    for (int32 Clip = 0; Clip < ClipCount; ++Clip)
    {
        const int32 Index  = Read(Cursor);
        const int32 Length = Read(Cursor + 4);
        Cursor += FxmbClipHeaderSize;

        Out.RecordByClip.Add(Index, TPair<int32, int32>(int32(Cursor), Length));
        Cursor += Length;
    }
    return true;
}
