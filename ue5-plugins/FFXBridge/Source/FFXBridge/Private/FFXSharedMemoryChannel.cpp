#include "FFXSharedMemoryChannel.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

bool FFXSharedMemoryChannel::Open(const TCHAR* Name, int32 Size, bool bWritable)
{
#if PLATFORM_WINDOWS
    Handle = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, Size, Name);
    if (!Handle)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: CreateFileMapping (%s) failed (%d)"), Name, GetLastError());
        return false;
    }

    MappedPtr = MapViewOfFile(Handle, bWritable ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, Size);
    if (!MappedPtr)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: MapViewOfFile (%s) failed (%d)"), Name, GetLastError());
        CloseHandle(Handle);
        Handle = nullptr;
        return false;
    }

    return true;
#else
    return false;
#endif
}

void FFXSharedMemoryChannel::Close()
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
