#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Channels/FFXChannels.h"
#include "Channels/FFXChannelSubsystem.h"

// Bot: The channels for an editor tool that asks something of FFX, in play or out of it: the play world's while its bridge
// runs, otherwise its own. FFX follows one session of UE5's at a time, so every tool with a request running shares this one, and
// it goes with the last of them.
class FFFXEditorChannels
{
public:
    static TSharedRef<FFFXEditorChannels> Share();

    // Bot: Once per poll, before anything else here. Also lets an FFX held at its first frame run on, as one that is still
    // booting has to before it answers.
    void Refresh();

    // Bot: False until FFX runs.
    template <typename T>
    bool Send(const FString& Name, const T& Message)
    {
        if (UFFXChannelSubsystem* Playing = FindPlaying()) return Playing->Send(Name, Message);
        return SendOwn(Name, *TBaseStructure<T>::Get(), &Message);
    }

    template <typename T>
    bool GetState(const FString& Name, T& Value)
    {
        if (UFFXChannelSubsystem* Playing = FindPlaying()) return Playing->GetState(Name, Value);
        return ReadOwn(Name, *TBaseStructure<T>::Get(), &Value);
    }

private:
    static UFFXChannelSubsystem* FindPlaying();

    bool SendOwn(const FString& Name, const UScriptStruct& Struct, const void* Message);
    bool ReadOwn(const FString& Name, const UScriptStruct& Struct, void* Out);

    TUniquePtr<FFFXChannels> Own;
};

#endif
