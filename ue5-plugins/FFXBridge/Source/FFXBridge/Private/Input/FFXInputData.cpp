#include "Input/FFXInputData.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

bool FFXSharedInputWriter::Open()
{
#if PLATFORM_WINDOWS
    Handle = CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        0,
        FFX_INPUT_MEMORY_SIZE,
        FFX_INPUT_MEMORY_NAME);

    if (!Handle)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: CreateFileMapping (input) failed (%d)"), GetLastError());
        return false;
    }

    MappedPtr = MapViewOfFile(Handle, FILE_MAP_WRITE, 0, 0, FFX_INPUT_MEMORY_SIZE);
    if (!MappedPtr)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: MapViewOfFile (input) failed (%d)"), GetLastError());
        CloseHandle(Handle);
        Handle = nullptr;
        return false;
    }

    return true;
#else
    return false;
#endif
}

void FFXSharedInputWriter::Close()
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

void FFXSharedInputWriter::Write(const FFXInputState& State)
{
    if (!MappedPtr)
        return;

    uint8* P = static_cast<uint8*>(MappedPtr);

    *reinterpret_cast<uint32*>(P + FFXInputOffsets::ButtonMask) = State.ButtonMask;

    // Written last so a reader that only checks Frame for freshness never sees a torn write.
    *reinterpret_cast<uint32*>(P + FFXInputOffsets::Frame) = ++FrameCounter;
}
