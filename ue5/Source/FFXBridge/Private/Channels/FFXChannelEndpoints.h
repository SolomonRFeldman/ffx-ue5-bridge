#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: FFX's side of the channels: one session for each time FFX starts, over once its process is gone.
class FFFXRemoteEndpoint
{
public:
    ~FFFXRemoteEndpoint();

    // Bot: True when the session changed: FFX started, restarted or stopped.
    bool Follow();

    // Bot: 0 while no FFX runs.
    uint32 GetSession() const { return Session; }

    // Bot: Goes up with each channel FFX opens.
    uint32 GetRevision() const;

    // Bot: The number of its last send.
    uint32 GetLastSend() const;

    // Bot: Before its first send, as while it loads, it misses what is sent.
    bool IsInStep() const { return Session != 0 && GetLastSend() != 0; }

private:
    uint32 ReadSession();
    void CloseProcess();

    FFXSharedMemoryChannel Section;
    uint32 Session = 0;
    uint32 EndedSession = 0;
    void* Process = nullptr;
};

// Bot: UE5's side of the channels, open for as long as a game plays.
class FFFXOwnEndpoint
{
public:
    FFFXOwnEndpoint();
    ~FFFXOwnEndpoint();

    uint32 GetSession() const { return Session; }
    void AnnounceChannel();

    // Bot: The number of the send that begins.
    uint32 BeginSend();

private:
    FFXSharedMemoryChannel Section;
    uint32 Session;
    uint32 Revision = 0;
    uint32 Send = 0;
};
