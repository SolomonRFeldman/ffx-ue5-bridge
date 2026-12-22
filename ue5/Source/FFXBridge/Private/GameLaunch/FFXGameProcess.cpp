#include "GameLaunch/FFXGameProcess.h"

#include "GameLaunch/FFXInstall.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

FFXGameProcess::~FFXGameProcess()
{
#if PLATFORM_WINDOWS
    if (Process) CloseHandle(Process);
    if (Job) CloseHandle(Job);
#endif
}

FString FFXGameProcess::Start(const FFXInstall& Install)
{
#if PLATFORM_WINDOWS
    check(!Process);

    Job = CreateJobObjectW(nullptr, nullptr);
    if (!Job) return FString::Printf(TEXT("CreateJobObject failed (%lu)"), GetLastError());

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION Limits = {};
    Limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(Job, JobObjectExtendedLimitInformation, &Limits, sizeof(Limits)))
        return FString::Printf(TEXT("SetInformationJobObject failed (%lu)"), GetLastError());

    const FString Stage0     = FPaths::ConvertRelativePathToFull(Install.Stage0());
    const FString WorkingDir = FPaths::ConvertRelativePathToFull(Install.FahrenheitBin());
    FString FfxExe           = FPaths::ConvertRelativePathToFull(Install.FfxExe());
    FPaths::MakePlatformFilename(FfxExe);
    FString CommandLine      = FString::Printf(TEXT("\"%s\" \"%s\""), *Stage0, *FfxExe);

    // Bot: Fahrenheit 1.0.0 attaches its crash handler as a debugger, and Windows gives a debugged FFX its slow debug heap
    // unless this is set; stage0 and FFX inherit it.
    FPlatformMisc::SetEnvironmentVar(TEXT("_NO_DEBUG_HEAP"), TEXT("1"));

    STARTUPINFOW Startup = {};
    Startup.cb = sizeof(Startup);
    PROCESS_INFORMATION Info = {};
    if (!CreateProcessW(*Stage0, CommandLine.GetCharArray().GetData(), nullptr, nullptr, false,
                        CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, *WorkingDir, &Startup, &Info))
        return FString::Printf(TEXT("couldn't start %s (%lu)"), *Stage0, GetLastError());

    // Bot: Assigned before it runs, so FFX, which stage0 creates, starts inside the job too.
    if (!AssignProcessToJobObject(Job, Info.hProcess))
    {
        const DWORD Error = GetLastError();
        TerminateProcess(Info.hProcess, 1);
        CloseHandle(Info.hThread);
        CloseHandle(Info.hProcess);
        return FString::Printf(TEXT("AssignProcessToJobObject failed (%lu)"), Error);
    }

    ResumeThread(Info.hThread);
    CloseHandle(Info.hThread);
    Process   = Info.hProcess;
    ProcessId = Info.dwProcessId;
    return FString();
#else
    return TEXT("FFX runs on Windows only");
#endif
}

bool FFXGameProcess::IsRunning() const
{
#if PLATFORM_WINDOWS
    return Process && WaitForSingleObject(Process, 0) == WAIT_TIMEOUT;
#else
    return false;
#endif
}
