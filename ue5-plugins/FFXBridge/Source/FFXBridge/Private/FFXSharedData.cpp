#include "FFXSharedData.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsPlatformMisc.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

bool FFXSharedMemoryReader::Open()
{
#if PLATFORM_WINDOWS
    Handle = CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READONLY,
        0,
        FFX_SHARED_MEMORY_SIZE,
        FFX_SHARED_MEMORY_NAME);

    if (!Handle)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: CreateFileMapping failed (%d)"), GetLastError());
        return false;
    }

    MappedPtr = MapViewOfFile(Handle, FILE_MAP_READ, 0, 0, FFX_SHARED_MEMORY_SIZE);
    if (!MappedPtr)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: MapViewOfFile failed (%d)"), GetLastError());
        CloseHandle(Handle);
        Handle = nullptr;
        return false;
    }

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Shared memory opened OK (%d bytes)"), FFX_SHARED_MEMORY_SIZE);
    return true;
#else
    return false;
#endif
}

int32 FFXSharedMemoryReader::ScanUIElements(FFXUIElement* OutElements, int32 MaxElements)
{
    if (!MappedPtr || MaxElements <= 0)
        return 0;

    const uint8* P = static_cast<const uint8*>(MappedPtr);
    int32 Count = 0;

    for (int32 i = 0; i < MaxElements; i++)
    {
        const auto* Raw = reinterpret_cast<const FFXUIElementRaw*>(P + FFX_UI_HEADER_BYTES + i * FFX_UI_ELEMENT_BYTES);
        if (Raw->Kind != FFX_EK_SHAPE && Raw->Kind != FFX_EK_FONT)
            break;

        OutElements[Count].Kind = Raw->Kind;
        OutElements[Count].Arg0 = Raw->Arg0;
        OutElements[Count].Arg1 = Raw->Arg1;
        OutElements[Count].A0 = Raw->A0;
        OutElements[Count].A1 = Raw->A1;
        OutElements[Count].A2 = Raw->A2;
        OutElements[Count].A3 = Raw->A3;
        OutElements[Count].A4 = Raw->A4;
        OutElements[Count].A5 = Raw->A5;
        OutElements[Count].T0 = Raw->T0;
        OutElements[Count].T1 = Raw->T1;
        OutElements[Count].T2 = Raw->T2;
        Count++;
    }

    return Count;
}

void FFXSharedMemoryReader::Close()
{
#if PLATFORM_WINDOWS
    if (MappedPtr)
    {
        UnmapViewOfFile(MappedPtr);
        MappedPtr = nullptr;
    }
    if (Handle)
    {
        CloseHandle(Handle);
        Handle = nullptr;
    }
#endif
}

bool FFXSharedMemoryReader::Read(FFXSharedData& OutData)
{
    if (!MappedPtr)
        return false;

    const uint8* P = static_cast<const uint8*>(MappedPtr);

    uint32 NewFrame = *reinterpret_cast<const uint32*>(P + FFXSharedOffsets::Frame);
    if (NewFrame == OutData.Frame)
        return false;

    OutData.Frame = NewFrame;
    OutData.Delta = *reinterpret_cast<const float*>(P + FFXSharedOffsets::Delta);

    auto ReadMatrix16 = [&](int32 Offset) -> FMatrix
    {
        const float* F = reinterpret_cast<const float*>(P + Offset);
        return FMatrix(
            FPlane(F[0],  F[1],  F[2],  F[3]),
            FPlane(F[4],  F[5],  F[6],  F[7]),
            FPlane(F[8],  F[9],  F[10], F[11]),
            FPlane(F[12], F[13], F[14], F[15])
        );
    };

    OutData.ViewMatrix = ReadMatrix16(FFXSharedOffsets::View);
    OutData.ProjectionMatrix = ReadMatrix16(FFXSharedOffsets::Proj);
    OutData.ViewProjectionMatrix = ReadMatrix16(FFXSharedOffsets::VP);

    const float* PosF = reinterpret_cast<const float*>(P + FFXSharedOffsets::Pos);
    OutData.WorldPosition = FVector(PosF[0], PosF[1], PosF[2]);

    const float* FwdF = reinterpret_cast<const float*>(P + FFXSharedOffsets::Fwd);
    OutData.Forward = FVector(FwdF[0], FwdF[1], FwdF[2]);

    OutData.NearClip = *reinterpret_cast<const float*>(P + FFXSharedOffsets::NearFar);
    OutData.FarClip = *reinterpret_cast<const float*>(P + FFXSharedOffsets::NearFar + 4);
    OutData.Flags = *reinterpret_cast<const uint32*>(P + FFXSharedOffsets::Flags);

    const float* CharPosF = reinterpret_cast<const float*>(P + FFXSharedOffsets::CharPos);
    OutData.CharacterPosition = FVector(CharPosF[0], CharPosF[1], CharPosF[2]);

    return true;
}
