#include "Input/FFXKeyBindingsChannel.h"

namespace
{
    constexpr TCHAR KeyBindingsMemoryName[] = TEXT("FFX_UE5_KeyBindings");
    constexpr int32 KeyBindingsMemorySize = 8192;

    constexpr int32 OffsetPublished = 0;
    constexpr int32 OffsetRowCount = 4;
    constexpr int32 OffsetBindingsVersion = 8;
    constexpr int32 OffsetBindingCount = 12;
    constexpr int32 OffsetBindings = 16;
    constexpr int32 MaxBindings = 64;
    constexpr int32 BindingSize = 8;

    constexpr int32 KeyBindingsOffsetRows = 576;
    constexpr int32 RowSize = 128;
    constexpr int32 MaxRows = (KeyBindingsMemorySize - KeyBindingsOffsetRows) / RowSize;

    constexpr int32 RowDevice = 0;
    constexpr int32 RowSlots = 4;
    constexpr int32 RowDefaults = 12;
    constexpr int32 RowLabel = 20;
    constexpr int32 LabelSize = RowSize - RowLabel;

    constexpr int32 ReadAttempts = 4;
}

bool FFXKeyBindingsChannel::Open()
{
    return Channel.Open(KeyBindingsMemoryName, KeyBindingsMemorySize, true);
}

void FFXKeyBindingsChannel::Close()
{
    Channel.Close();
}

bool FFXKeyBindingsChannel::Read(TArray<FFXBindingRow>& OutRows) const
{
    for (int32 Attempt = 0; Attempt < ReadAttempts; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(OffsetPublished);
        if (Before == 0 || Before % 2 != 0) continue;

        const int32 RowCount = FMath::Min(static_cast<int32>(Channel.ReadUInt32(OffsetRowCount)), MaxRows);
        OutRows.Reset(RowCount);
        for (int32 Index = 0; Index < RowCount; ++Index)
        {
            const int32 At = KeyBindingsOffsetRows + Index * RowSize;
            FFXBindingRow& Row = OutRows.AddDefaulted_GetRef();
            Row.Device = static_cast<EFFXBindingDevice>(Channel.ReadByte(At + RowDevice));
            for (int32 Column = 0; Column < UE_ARRAY_COUNT(Row.Slots); ++Column)
            {
                Row.Slots[Column].Slot = static_cast<int32>(Channel.ReadUInt32(At + RowSlots + Column * 4));
                Row.Slots[Column].DefaultCode = static_cast<int32>(Channel.ReadUInt32(At + RowDefaults + Column * 4));
            }
            ANSICHAR Label[LabelSize];
            Channel.ReadBytes(At + RowLabel, reinterpret_cast<uint8*>(Label), LabelSize);
            Label[LabelSize - 1] = '\0';
            Row.Label = UTF8_TO_TCHAR(Label);
        }

        if (Channel.ReadUInt32(OffsetPublished) == Before) return true;
    }
    OutRows.Reset();
    return false;
}

void FFXKeyBindingsChannel::Write(TConstArrayView<FFXBinding> Bindings)
{
    if (Bindings.Num() > MaxBindings)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: %d of FFX's key bindings are set; FFX takes %d. FFX keeps the ones it has."), Bindings.Num(), MaxBindings);
        return;
    }
    for (int32 Index = 0; Index < Bindings.Num(); ++Index)
    {
        Channel.WriteUInt32(OffsetBindings + Index * BindingSize, static_cast<uint32>(Bindings[Index].Slot));
        Channel.WriteUInt32(OffsetBindings + Index * BindingSize + 4, static_cast<uint32>(Bindings[Index].Code));
    }
    Channel.WriteUInt32(OffsetBindingCount, Bindings.Num());
    FPlatformMisc::MemoryBarrier();
    // Bot: Bumped from what the section holds, so a new UE5 session never repeats a version the mod already applied.
    Channel.WriteUInt32(OffsetBindingsVersion, FMath::Max(Channel.ReadUInt32(OffsetBindingsVersion) + 1, 1u));
}
