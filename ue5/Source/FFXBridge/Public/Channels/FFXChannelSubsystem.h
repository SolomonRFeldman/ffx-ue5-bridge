#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXChannelSubsystem.generated.h"

class FFFXChannels;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFFXChannelsReceived);

// Bot: Trades named values with a mod's code in FFX, which makes the same calls on the mod DLL's Ue5Channels. A value is a
// struct whose properties have the names FFX's have, in any order and case, and a bool may start with a b; it may leave out
// some that FFX sends. Numbers, bools, enums, strings, arrays and structs of them cross; a number may be a wider type here.
// Names start with the mod's id, as in "blitz-hud.match"; those starting with "ffx." are the bridge's. What FFX sent in the
// update being shown is here before anything ticks. In C++, open a channel once and keep it; in Blueprint, each node names
// its channel. What is wrong with one is in Saved/Logs/Channels.log. Game thread only.
UCLASS(MinimalAPI)
class UFFXChannelSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    FFXBRIDGE_API virtual void Deinitialize() override;

    template <typename T>
    TFFXStateSender<T> SendState(const FString& Name) { return TFFXStateSender<T>(OpenStateSender(Name, *TBaseStructure<T>::Get())); }

    template <typename T>
    TFFXEventSender<T> SendEvents(const FString& Name) { return TFFXEventSender<T>(OpenEventSender(Name, *TBaseStructure<T>::Get())); }

    template <typename T>
    TFFXStoreSender<T> SendStore(const FString& Name) { return TFFXStoreSender<T>(OpenStoreSender(Name, *TBaseStructure<T>::Get())); }

    template <typename T>
    TFFXStateReceiver<T> ReceiveState(const FString& Name) { return TFFXStateReceiver<T>(OpenStateReceiver(Name, *TBaseStructure<T>::Get())); }

    template <typename T>
    TFFXEventReceiver<T> ReceiveEvents(const FString& Name) { return TFFXEventReceiver<T>(OpenEventReceiver(Name, *TBaseStructure<T>::Get())); }

    template <typename T>
    TFFXStoreReceiver<T> ReceiveStore(const FString& Name) { return TFFXStoreReceiver<T>(OpenStoreReceiver(Name, *TBaseStructure<T>::Get())); }

    // Bot: Any channel, either way, as text.
    FFXBRIDGE_API FString Describe(const FString& Name);

    // Bot: FFX sent what it had, once for each of its steps, before anything ticks, or it started or stopped. Read events
    // from here rather than from Tick, which misses those of a frame its actor doesn't tick in.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Channels")
    FFFXChannelsReceived OnReceived;

    // Bot: The bridge's: a frame starts, FFX's step is in, and FFX is about to be released.
    // True when FFX started or stopped.
    bool BeginFrame();
    void ReceiveFromFfx();
    void SendToFfx();

    // Bot: The value FFX has from its next step on.
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Set State", CustomStructureParam = "Value"))
    FFXBRIDGE_API void K2_SetState(const FString& Name, const int32& Value);

    UFUNCTION(BlueprintCallable, Category = "FFX|Channels", meta = (DisplayName = "Clear State"))
    FFXBRIDGE_API void K2_ClearState(const FString& Name);

    // Bot: False while FFX isn't running or is still starting, as it would miss it.
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Send Event", CustomStructureParam = "Event"))
    FFXBRIDGE_API bool K2_SendEvent(const FString& Name, const int32& Event);

    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Set Stored", CustomStructureParam = "Piece"))
    FFXBRIDGE_API void K2_SetStored(const FString& Name, const FString& Key, const int32& Piece);

    UFUNCTION(BlueprintCallable, Category = "FFX|Channels", meta = (DisplayName = "Remove Stored"))
    FFXBRIDGE_API void K2_RemoveStored(const FString& Name, const FString& Key);

    // Bot: False while FFX has set none.
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Get State", CustomStructureParam = "Value"))
    FFXBRIDGE_API bool K2_GetState(const FString& Name, int32& Value);

    // Bot: What happened in the FFX update that came in this frame, in order; none on a frame with no new update. Best read
    // from On Received.
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Get Events", ArrayParm = "Events"))
    FFXBRIDGE_API int32 K2_GetEvents(const FString& Name, TArray<int32>& Events);

    // Bot: False when FFX keeps nothing under the key.
    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Get Stored", CustomStructureParam = "Piece"))
    FFXBRIDGE_API bool K2_GetStored(const FString& Name, const FString& Key, int32& Piece);

    UFUNCTION(BlueprintCallable, Category = "FFX|Channels", meta = (DisplayName = "Get Stored Keys"))
    FFXBRIDGE_API TArray<FString> K2_GetStoredKeys(const FString& Name);

private:
    DECLARE_FUNCTION(execK2_SetState);
    DECLARE_FUNCTION(execK2_SendEvent);
    DECLARE_FUNCTION(execK2_SetStored);
    DECLARE_FUNCTION(execK2_GetState);
    DECLARE_FUNCTION(execK2_GetEvents);
    DECLARE_FUNCTION(execK2_GetStored);

    FFXBRIDGE_API TSharedRef<IFFXStateSender> OpenStateSender(const FString& Name, const UScriptStruct& Struct);
    FFXBRIDGE_API TSharedRef<IFFXEventSender> OpenEventSender(const FString& Name, const UScriptStruct& Struct);
    FFXBRIDGE_API TSharedRef<IFFXStoreSender> OpenStoreSender(const FString& Name, const UScriptStruct& Struct);
    FFXBRIDGE_API TSharedRef<IFFXStateReceiver> OpenStateReceiver(const FString& Name, const UScriptStruct& Struct);
    FFXBRIDGE_API TSharedRef<IFFXEventReceiver> OpenEventReceiver(const FString& Name, const UScriptStruct& Struct);
    FFXBRIDGE_API TSharedRef<IFFXStoreReceiver> OpenStoreReceiver(const FString& Name, const UScriptStruct& Struct);

    TPimplPtr<FFFXChannels> Channels;
};
