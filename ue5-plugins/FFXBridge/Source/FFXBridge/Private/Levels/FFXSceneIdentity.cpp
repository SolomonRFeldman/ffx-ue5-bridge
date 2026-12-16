#include "Levels/FFXSceneIdentity.h"

bool FFXSceneIdentityReader::Poll(FFXSceneIdentity& Out)
{
    if (!Channel.IsOpen()
        && !Channel.Open(FFX_SCENE_IDENTITY_MEMORY_NAME, FFX_SCENE_IDENTITY_MEMORY_SIZE, false))
        return false;

    if (Channel.ReadUInt32(FFXSceneIdentityOffsets::Version) != SampleVersion)
        ReadSample();

    if (SampleVersion == 0)
        return false;

    Out = Sample;
    return true;
}

void FFXSceneIdentityReader::ReadSample()
{
    for (int32 Attempt = 0; Attempt < 4; ++Attempt)
    {
        const uint32 VersionBefore = Channel.ReadUInt32(FFXSceneIdentityOffsets::Version);
        if (VersionBefore == 0 || (VersionBefore & 1u))
            continue;

        const int32 LevelLength = Channel.ReadUInt16(FFXSceneIdentityOffsets::LevelLength);
        const int32 NameLength  = Channel.ReadUInt16(FFXSceneIdentityOffsets::NameLength);
        if (FFXSceneIdentityOffsets::Text + LevelLength + NameLength > FFX_SCENE_IDENTITY_MEMORY_SIZE)
            continue;

        const bool bScriptTakeover = Channel.ReadByte(FFXSceneIdentityOffsets::ScriptTakeover) != 0;
        TArray<uint8, TInlineAllocator<256>> TextBytes;
        TextBytes.SetNumUninitialized(LevelLength + NameLength);
        Channel.ReadBytes(FFXSceneIdentityOffsets::Text, TextBytes.GetData(), LevelLength + NameLength);

        if (Channel.ReadUInt32(FFXSceneIdentityOffsets::Version) != VersionBefore)
            continue;

        const auto ToString = [](const uint8* Data, int32 Length)
        {
            const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Data), Length);
            return FString(Converted.Length(), Converted.Get());
        };

        SampleVersion      = VersionBefore;
        Sample.LevelName   = LevelLength > 0 ? ToString(TextBytes.GetData(), LevelLength) : FString();
        Sample.DisplayName = NameLength > 0 ? ToString(TextBytes.GetData() + LevelLength, NameLength) : FString();
        Sample.bScriptTakeover = bScriptTakeover;
        return;
    }
}

bool FFXSceneIdentityReader::ParseAreaAndFolder(const FString& LevelName, FString& OutArea, FString& OutFolder)
{
    TArray<FString> Parts;
    LevelName.ParseIntoArray(Parts, TEXT("/"));
    if (Parts.Num() < 3)
        return false;

    OutArea = Parts[1];
    OutFolder = Parts[2];
    return true;
}
