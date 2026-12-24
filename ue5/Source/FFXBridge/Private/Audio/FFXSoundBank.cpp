#include "Audio/FFXSoundBank.h"

#include "Audio/FFXImaAdpcm.h"
#include "GameLaunch/FFXDataArchive.h"
#include "Serialization/MemoryReader.h"
#include "Sound/SoundWavePCMBuffer.h"

namespace
{
    constexpr uint32 SoundBankMagic = 0x35425346; // Bot: "FSB5", little endian.
    constexpr uint32 SoundBankVersion = 1;
    constexpr uint32 ImaAdpcmCodec = 7;
    constexpr int64 BankHeaderLength = 60;
    constexpr int64 SoundAlignment = 16;

    int32 SampleRateOf(uint64 Code)
    {
        const int32 Rates[] = {4000, 8000, 11000, 11025, 16000, 22050, 24000, 32000, 44100, 48000, 96000};
        return Code < UE_ARRAY_COUNT(Rates) ? Rates[Code] : 0;
    }
}

TOptional<FFXSoundBank> FFXSoundBank::Open(const FFXDataArchive& Archive, const FString& Path)
{
    FFXSoundBank Bank(Archive, Path);
    if (Bank.ReadList()) return Bank;

    UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s isn't an FFX sound bank this can read."), *Path);
    return {};
}

bool FFXSoundBank::ReadList()
{
    TArray64<uint8> Header;
    if (!Archive.ReadPart(Path, 0, BankHeaderLength, Header)) return false;

    uint32 Magic = 0, Version = 0, Count = 0, EntriesLength = 0, NamesLength = 0, DataLength = 0, Codec = 0;
    FMemoryReaderView Counts(MakeMemoryView(Header));
    Counts << Magic << Version << Count << EntriesLength << NamesLength << DataLength << Codec;
    if (Magic != SoundBankMagic || Version != SoundBankVersion || Codec != ImaAdpcmCodec) return false;

    TArray64<uint8> List;
    if (!Archive.ReadPart(Path, BankHeaderLength, int64(EntriesLength) + NamesLength, List)) return false;

    const int64 DataStart = BankHeaderLength + EntriesLength + NamesLength;
    FMemoryReaderView Entries(MakeMemoryView(List));
    FMemoryReaderView NameOffsets(MakeMemoryView(List));
    NameOffsets.Seek(EntriesLength);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        // Bot: From the lowest bit: 1 for extra chunks after it, 4 for the rate, 1 for stereo, 28 for the place, 30 for the frames.
        uint64 Packed = 0;
        Entries << Packed;
        for (bool bMore = Packed & 1; bMore && !Entries.IsError();)
        {
            uint32 Chunk = 0;
            Entries << Chunk;
            bMore = Chunk & 1;
            Entries.Seek(Entries.Tell() + ((Chunk >> 1) & 0xFFFFFF));
        }

        uint32 NameOffset = 0;
        NameOffsets << NameOffset;
        const int64 NameStart = int64(EntriesLength) + NameOffset;
        if (Entries.IsError() || NameOffsets.IsError() || NameStart >= List.Num()) return false;

        const ANSICHAR* const Name = reinterpret_cast<const ANSICHAR*>(List.GetData() + NameStart);
        Sounds.Add(FString::ConstructFromPtrSize(Name, FCStringAnsi::Strnlen(Name, List.Num() - NameStart)),
            {
                .Start = DataStart + int64((Packed >> 6) & 0xFFFFFFF) * SoundAlignment,
                .Frames = int32(Packed >> 34),
                .Channels = (Packed >> 5) & 1 ? 2 : 1,
                .SampleRate = SampleRateOf((Packed >> 1) & 0xF),
            });
    }
    return true;
}

USoundWavePCMBuffer* FFXSoundBank::Read(const FString& Name) const
{
    const FSound* Sound = Sounds.Find(Name);
    if (!Sound)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: FFX's sound bank %s has no sound %s."), *Path, *Name);
        return nullptr;
    }

    TArray64<uint8> Encoded;
    if (!Archive.ReadPart(Path, Sound->Start, FFXImaAdpcm::EncodedLength(Sound->Frames, Sound->Channels), Encoded)) return nullptr;

    USoundWavePCMBuffer* Wave = NewObject<USoundWavePCMBuffer>();
    Wave->SetPCMData(FFXImaAdpcm::DecodeToStereo(Encoded, Sound->Frames, Sound->Channels), 2, Sound->SampleRate);
    return Wave;
}
