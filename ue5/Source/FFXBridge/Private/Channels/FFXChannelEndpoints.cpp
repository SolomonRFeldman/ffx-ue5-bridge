#include "Channels/FFXChannelEndpoints.h"

#include "Channels/FFXChannelLayout.h"
#include "Channels/FFXChannelLog.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

FFFXRemoteEndpoint::~FFFXRemoteEndpoint()
{
    CloseProcess();
}

void FFFXRemoteEndpoint::CloseProcess()
{
    if (Process) CloseHandle(Process);
    Process = nullptr;
}

bool FFFXRemoteEndpoint::Follow()
{
    const uint32 Now = ReadSession();
    if (Now == Session) return false;

    if (Now == 0) EndedSession = Session;
    Session = Now;
    return true;
}

uint32 FFFXRemoteEndpoint::ReadSession()
{
    if (!Section.IsOpen() && !Section.OpenExisting(FFXChannelLayout::FfxEndpointName, FFXChannelLayout::EndpointSize)) return 0;

    const uint32 Written = Section.ReadUInt32(FFXChannelLayout::OffEndpointSession);
    if (Written == 0 || Written == EndedSession) return 0;
    if (Written != Session)
    {
        CloseProcess();
        if (Section.ReadUInt32(FFXChannelLayout::OffEndpointVersion) != FFXChannelLayout::Version)
        {
            FFXChannelLog::Get().Error(FString::Printf(TEXT("FFX's mod has channel layout %u and UE5 %u; build both from one checkout"),
                Section.ReadUInt32(FFXChannelLayout::OffEndpointVersion), FFXChannelLayout::Version));
            EndedSession = Written;
            return 0;
        }
        Process = OpenProcess(SYNCHRONIZE, false, Section.ReadUInt32(FFXChannelLayout::OffEndpointProcess));
        if (!Process)
        {
            if (GetLastError() == ERROR_ACCESS_DENIED)
                FFXChannelLog::Get().Error(TEXT("Windows won't let UE5 follow FFX, as when only FFX runs as administrator; run both the same way"));
            EndedSession = Written;
            return 0;
        }
    }
    const bool bRunning = WaitForSingleObject(Process, 0) == WAIT_TIMEOUT;
    return bRunning ? Written : 0;
}

uint32 FFFXRemoteEndpoint::GetRevision() const
{
    return Section.ReadUInt32(FFXChannelLayout::OffEndpointRevision);
}

uint32 FFFXRemoteEndpoint::GetLastSend() const
{
    return Section.ReadUInt32(FFXChannelLayout::OffEndpointSend);
}

FFFXOwnEndpoint::FFFXOwnEndpoint()
    : Session(FMath::Max(GetTypeHash(FGuid::NewGuid()), 1u))
{
    Section.Open(FFXChannelLayout::Ue5EndpointName, FFXChannelLayout::EndpointSize, true);
    Section.WriteUInt32(FFXChannelLayout::OffEndpointSession, 0);
    Section.WriteUInt32(FFXChannelLayout::OffEndpointVersion, FFXChannelLayout::Version);
    Section.WriteUInt32(FFXChannelLayout::OffEndpointProcess, FPlatformProcess::GetCurrentProcessId());
    Section.WriteUInt32(FFXChannelLayout::OffEndpointRevision, 0);
    Section.WriteUInt32(FFXChannelLayout::OffEndpointSend, 0);
    FPlatformMisc::MemoryBarrier();
    Section.WriteUInt32(FFXChannelLayout::OffEndpointSession, Session);
}

FFFXOwnEndpoint::~FFFXOwnEndpoint()
{
    // Bot: A play session that began before this one ended has the section now.
    if (Section.ReadUInt32(FFXChannelLayout::OffEndpointSession) == Session) Section.WriteUInt32(FFXChannelLayout::OffEndpointSession, 0);
}

void FFFXOwnEndpoint::AnnounceChannel()
{
    FPlatformMisc::MemoryBarrier();
    Section.WriteUInt32(FFXChannelLayout::OffEndpointRevision, ++Revision);
}

uint32 FFFXOwnEndpoint::BeginSend()
{
    Section.WriteUInt32(FFXChannelLayout::OffEndpointSend, ++Send);
    return Send;
}
