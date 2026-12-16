#include "CharacterAnimation/Transport/FFXMotionBankMirror.h"

#include "CharacterAnimation/Motion/FFXMotionClip.h"

namespace
{
    // Bot: The mod's MotionBankMirror.StoreName.
    const TCHAR* BankStoreName = TEXT("FFX_UE5_MotionBanks");

    constexpr uint32 FxmbMagic          = 0x424D5846; // 'FXMB'
    constexpr uint32 FxmbVersion        = 2;
    constexpr int32  FxmbHeaderSize     = 20;
    constexpr int32  FxmbClipHeaderSize = 8;
}

FFXMotionBankMirror::FFXMotionBankMirror()
    : Store(BankStoreName)
{
}

bool FFXMotionBankMirror::Open()
{
    if (!Store.Open()) return false;

    ReadArrivedBanks();
    return true;
}

TArray<FString> FFXMotionBankMirror::Sync()
{
    if (!Store.Refresh()) return {};

    TArray<FString> Unloaded = Store.TakeLeft();
    for (const FString& BankKey : Unloaded) Banks.Remove(BankKey);

    ReadArrivedBanks();
    return Unloaded;
}

void FFXMotionBankMirror::ReadArrivedBanks()
{
    for (const FString& BankKey : Store.GetKeys())
    {
        if (Banks.Contains(BankKey)) continue;

        FString SectionName;
        int32   Length = 0;
        Store.Locate(BankKey, SectionName, Length);

        Banks.Add(BankKey, UE::Tasks::Launch(UE_SOURCE_LOCATION,
            [BankKey, SectionName, Length] { return ReadBank(BankKey, SectionName, Length); }));
    }
}

TSharedPtr<const FFFXMotionClip> FFXMotionBankMirror::FindClip(const FString& BankKey, int32 ClipIndex, FString& Error)
{
    UE::Tasks::TTask<TSharedPtr<const FBank>>* Reading = Banks.Find(BankKey);
    if (!Reading)
    {
        Error = FString::Printf(TEXT("bank %s is not loaded in FFX (not in %s)"), *BankKey, Store.GetName());
        return nullptr;
    }

    if (!Reading->IsCompleted())
    {
        Error = FString::Printf(TEXT("bank %s is still being read"), *BankKey);
        return nullptr;
    }

    const FBank& Bank = *Reading->GetResult();
    if (!Bank.Error.IsEmpty())
    {
        Error = Bank.Error;
        return nullptr;
    }

    const TSharedRef<const FFFXMotionClip>* Clip = Bank.Clips.Find(ClipIndex);
    if (!Clip)
    {
        Error = FString::Printf(TEXT("bank %s holds no clip %d"), *BankKey, ClipIndex);
        return nullptr;
    }
    return *Clip;
}

void FFXMotionBankMirror::ForEachReadBank(TFunctionRef<void(const FString& BankKey, const TArray<int32>& MotionIds)> Visit)
{
    for (auto& [BankKey, Reading] : Banks)
    {
        if (Reading.IsCompleted()) Visit(BankKey, Reading.GetResult()->MotionIds);
    }
}

TSharedPtr<const FFXMotionBankMirror::FBank> FFXMotionBankMirror::ReadBank(const FString& BankKey, const FString& SectionName, int32 Length)
{
    const TSharedRef<FBank> Bank = MakeShared<FBank>();

    TArray<uint8> Bytes;
    if (!FFXMirrorStore::ReadSection(SectionName, Length, Bytes))
    {
        Bank->Error = FString::Printf(TEXT("bank %s left FFX before it could be read"), *BankKey);
        return Bank;
    }

    auto ReadInt = [&Bytes](int64 Offset) { int32 Value = 0; FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(Value)); return Value; };

    if (uint32(ReadInt(0)) != FxmbMagic || uint32(ReadInt(4)) != FxmbVersion)
    {
        Bank->Error = FString::Printf(TEXT("bank %s is not an FXMB v%u payload"), *BankKey, FxmbVersion);
        return Bank;
    }

    const int32 ClipCount   = ReadInt(12);
    const int32 MotionCount = ReadInt(16);
    Bank->MotionIds.Append(reinterpret_cast<const int32*>(Bytes.GetData() + FxmbHeaderSize), MotionCount);

    int64 Cursor = FxmbHeaderSize + MotionCount * sizeof(int32);
    for (int32 Entry = 0; Entry < ClipCount; ++Entry)
    {
        const int32 Index        = ReadInt(Cursor);
        const int32 RecordLength = ReadInt(Cursor + 4);
        Cursor += FxmbClipHeaderSize;

        const TSharedRef<FFFXMotionClip> Clip = MakeShared<FFFXMotionClip>();
        FFFXMotionClip::Read(TConstArrayView<uint8>(Bytes.GetData() + Cursor, RecordLength), *Clip);
        Bank->Clips.Add(Index, Clip);
        Cursor += RecordLength;
    }
    return Bank;
}
