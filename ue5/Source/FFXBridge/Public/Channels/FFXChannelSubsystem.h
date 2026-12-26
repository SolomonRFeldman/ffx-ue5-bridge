#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXChannelSubsystem.generated.h"

struct FFFXChannels;

// Bot: Trades named values with a mod's code in FFX, which uses the mod DLL's Ue5Channels. A value is a struct whose
// properties have the names FFX's have, in any order and case, and a bool may start with a b; it may leave out some that
// FFX sends. Numbers, bools, enums, strings, arrays and structs of them cross; a number may be a wider type here.
// Names start with the mod's id, as in "blitz-hud.match". What FFX sent in the update being shown is here before
// anything ticks. Game thread only.
UCLASS(MinimalAPI)
class UFFXChannelSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    FFXBRIDGE_API virtual void Deinitialize() override;

    // Bot: The latest value FFX set; false, leaving Value alone, while FFX sends none.
    template <typename T>
    bool GetState(const FString& Name, T& Value) { return ReadState(Name, *TBaseStructure<T>::Get(), &Value); }

    // Bot: What happened in the FFX update that came in this frame, in order; none on a frame with no new update.
    template <typename T>
    int32 GetMoments(const FString& Name, TArray<T>& Moments)
    {
        Moments.Reset();
        return ReadMoments(Name, *TBaseStructure<T>::Get(), [&Moments](int32 Count) -> void* { Moments.SetNum(Count); return Moments.GetData(); });
    }

    // Bot: A piece FFX keeps under a key. It's read anew each call, so call again only when its version changes.
    template <typename T>
    bool GetStored(const FString& Name, const FString& Key, T& Value) { return ReadStored(Name, Key, *TBaseStructure<T>::Get(), &Value); }

    // Bot: Changes whenever FFX replaces the piece; 0 while it keeps none under that key.
    UFUNCTION(BlueprintCallable, Category = "FFX|Channels")
    FFXBRIDGE_API int32 GetStoredVersion(const FString& Name, const FString& Key);

    UFUNCTION(BlueprintCallable, Category = "FFX|Channels")
    FFXBRIDGE_API TArray<FString> GetStoredKeys(const FString& Name);

    // Bot: Sets a value FFX reads until it's set again or cleared; it reaches FFX's next update.
    template <typename T>
    void SetState(const FString& Name, const T& Value) { WriteState(Name, *TBaseStructure<T>::Get(), &Value); }

    UFUNCTION(BlueprintCallable, Category = "FFX|Channels")
    FFXBRIDGE_API void ClearState(const FString& Name);

    // Bot: Hands FFX one message for its next step, also while paused; false when FFX isn't running.
    template <typename T>
    bool Send(const FString& Name, const T& Message) { return WriteMessage(Name, *TBaseStructure<T>::Get(), &Message); }

    // Bot: Any channel, either way, as text.
    FFXBRIDGE_API FString Describe(const FString& Name);

    // Bot: The bridge's: it begins play, a frame starts, FFX's update FrameId is in, and FFX is about to be released.
    void AttachBridge() { bHasBridge = true; }
    void BeginFrame();
    void ReceiveUpdate(uint32 FrameId);
    void SendPending();

    // Bot: False in a level with no bridge, where nothing reaches FFX or comes from it.
    bool HasBridge() const { return bHasBridge; }

    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Get State", CustomStructureParam = "Value"))
    FFXBRIDGE_API bool K2_GetState(const FString& Name, int32& Value);

    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Get Moments", ArrayParm = "Moments"))
    FFXBRIDGE_API int32 K2_GetMoments(const FString& Name, TArray<int32>& Moments);

    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Get Stored", CustomStructureParam = "Value"))
    FFXBRIDGE_API bool K2_GetStored(const FString& Name, const FString& Key, int32& Value);

    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Set State", CustomStructureParam = "Value"))
    FFXBRIDGE_API void K2_SetState(const FString& Name, const int32& Value);

    UFUNCTION(BlueprintCallable, CustomThunk, Category = "FFX|Channels", meta = (DisplayName = "Send Message", CustomStructureParam = "Message"))
    FFXBRIDGE_API bool K2_Send(const FString& Name, const int32& Message);

private:
    DECLARE_FUNCTION(execK2_GetState);
    DECLARE_FUNCTION(execK2_GetMoments);
    DECLARE_FUNCTION(execK2_GetStored);
    DECLARE_FUNCTION(execK2_SetState);
    DECLARE_FUNCTION(execK2_Send);

    FFXBRIDGE_API bool ReadState(const FString& Name, const UScriptStruct& Struct, void* Out);
    FFXBRIDGE_API int32 ReadMoments(const FString& Name, const UScriptStruct& Struct, TFunctionRef<void*(int32)> Resize);
    FFXBRIDGE_API bool ReadStored(const FString& Name, const FString& Key, const UScriptStruct& Struct, void* Out);
    FFXBRIDGE_API void WriteState(const FString& Name, const UScriptStruct& Struct, const void* Value);
    FFXBRIDGE_API bool WriteMessage(const FString& Name, const UScriptStruct& Struct, const void* Message);

    TPimplPtr<FFFXChannels> Channels;
    bool bHasBridge = false;
};
