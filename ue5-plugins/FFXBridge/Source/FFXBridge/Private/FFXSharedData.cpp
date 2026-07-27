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

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: Shared memory opened OK"));
    return true;
#else
    return false;
#endif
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
