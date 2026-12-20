#include "Display/FFXWindowSizeFollower.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
    // Bot: Phyre's window class; FFX's session is its process id (the mod's FfxSession).
    constexpr TCHAR FfxWindowClass[] = TEXT("PhyreFrameworkClass");

    struct FFfxWindowSearch
    {
        DWORD ProcessId;
        HWND Found;
    };

    BOOL CALLBACK MatchFfxWindow(HWND Window, LPARAM Param)
    {
        FFfxWindowSearch& Search = *reinterpret_cast<FFfxWindowSearch*>(Param);
        DWORD ProcessId = 0;
        GetWindowThreadProcessId(Window, &ProcessId);
        if (ProcessId != Search.ProcessId) return true;

        TCHAR ClassName[64];
        if (GetClassNameW(Window, ClassName, UE_ARRAY_COUNT(ClassName)) == 0 || FCString::Strcmp(ClassName, FfxWindowClass) != 0)
            return true;

        Search.Found = Window;
        return false;
    }

    HWND FindFfxWindow(uint32 FfxSession)
    {
        FFfxWindowSearch Search { FfxSession, nullptr };
        EnumWindows(MatchFfxWindow, reinterpret_cast<LPARAM>(&Search));
        return Search.Found;
    }
}
#endif

void FFXWindowSizeFollower::Follow(uint32 FfxSession, FIntPoint ScreenSize)
{
#if PLATFORM_WINDOWS
    if (FfxSession == 0 || ScreenSize.X <= 0 || ScreenSize.Y <= 0) return;

    const double Now = FPlatformTime::Seconds();
    if (ScreenSize != SettlingSize)
    {
        SettlingSize = ScreenSize;
        SettlingSince = Now;
    }
    if (Now - SettlingSince < SettleSeconds) return;

    HWND FfxWindow = static_cast<HWND>(Window);
    if (FfxSession != WindowSession || !IsWindow(FfxWindow))
    {
        FfxWindow = FindFfxWindow(FfxSession);
        Window = FfxWindow;
        WindowSession = FfxWindow ? FfxSession : 0;
        ForgetRequest();
        if (!FfxWindow) return;
    }

    RECT Client, Outer;
    if (!GetClientRect(FfxWindow, &Client) || !GetWindowRect(FfxWindow, &Outer)) return;
    if (Client.right == ScreenSize.X && Client.bottom == ScreenSize.Y)
    {
        ForgetRequest();
        return;
    }

    // Bot: The resize is posted to FFX's window thread, so its size reads stale for a frame or two after a request, and
    // a resize FFX refuses shows only as its size still differing once the request had time to land. Each size is
    // warned about once, however it fails.
    if (ScreenSize == RequestedSize)
    {
        if (Now - RequestedAt < RetrySeconds) return;
        if (!bWarnedForRequest)
        {
            bWarnedForRequest = true;
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: FFX's window stayed at %ldx%ld after a resize to %dx%d; retrying every %.0f s."),
                Client.right, Client.bottom, ScreenSize.X, ScreenSize.Y, RetrySeconds);
        }
    }
    else
    {
        bWarnedForRequest = false;
    }
    RequestedSize = ScreenSize;
    RequestedAt = Now;

    const int32 Width  = ScreenSize.X + (Outer.right - Outer.left) - Client.right;
    const int32 Height = ScreenSize.Y + (Outer.bottom - Outer.top) - Client.bottom;
    constexpr UINT Flags = SWP_ASYNCWINDOWPOS | SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE;
    if (SetWindowPos(FfxWindow, nullptr, 0, 0, Width, Height, Flags)) return;

    const DWORD Error = GetLastError();
    if (bWarnedForRequest) return;
    bWarnedForRequest = true;
    UE_LOG(LogTemp, Warning, TEXT("FFXBridge: couldn't resize FFX's window to %dx%d (%lu); FFX renders at %ldx%ld; retrying every %.0f s."),
        ScreenSize.X, ScreenSize.Y, Error, Client.right, Client.bottom, RetrySeconds);
#endif
}

void FFXWindowSizeFollower::ForgetRequest()
{
    RequestedSize = FIntPoint::ZeroValue;
    RequestedAt = 0.0;
    bWarnedForRequest = false;
}
