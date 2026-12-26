#include "Channels/FFXChannelSubsystem.h"

#include "Blueprint/BlueprintExceptionInfo.h"
#include "Channels/FFXChannels.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Stack.h"
#include "UObject/UnrealType.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXChannelSubsystem)

namespace
{
    FAutoConsoleCommandWithWorldAndArgs ShowChannelCommand(
        TEXT("ffx.ShowChannel"), TEXT("ffx.ShowChannel <name>: shows what a channel between FFX and UE5 holds, e.g. ffx.scene."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            constexpr float ShownSeconds = 10.0f;
            UFFXChannelSubsystem* Channels = World ? World->GetSubsystem<UFFXChannelSubsystem>() : nullptr;
            const FString Text = !Channels ? TEXT("[channels] no game is playing")
                : Args.IsEmpty() ? TEXT("[channels] name a channel, e.g. ffx.ShowChannel ffx.scene")
                : FString::Printf(TEXT("[channels] %s: %s"), *Args[0], *Channels->Describe(Args[0]));
            UE_LOG(LogTemp, Display, TEXT("%s"), *Text);
            if (GEngine) GEngine->AddOnScreenDebugMessage(INDEX_NONE, ShownSeconds, FColor::White, Text, false);
        }));

    struct FStructArgument
    {
        const UScriptStruct* Struct = nullptr;
        void* Value = nullptr;
    };

    // Bot: The struct wired to a node's wildcard pin.
    FStructArgument StepStruct(FFrame& Stack)
    {
        Stack.MostRecentProperty = nullptr;
        Stack.MostRecentPropertyAddress = nullptr;
        Stack.StepCompiledIn<FStructProperty>(nullptr);
        const FStructProperty* Property = CastField<FStructProperty>(Stack.MostRecentProperty);
        if (Property && Stack.MostRecentPropertyAddress) return { Property->Struct, Stack.MostRecentPropertyAddress };

        FBlueprintCoreDelegates::ThrowScriptException(Stack.Object, Stack,
            FBlueprintExceptionInfo(EBlueprintExceptionType::AccessViolation, INVTEXT("Connect a struct to the FFX channel node.")));
        return {};
    }
}

bool UFFXChannelSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXChannelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Channels = MakePimpl<FFFXChannels>();
}

void UFFXChannelSubsystem::Deinitialize()
{
    Channels.Reset();
    Super::Deinitialize();
}

void UFFXChannelSubsystem::BeginFrame()
{
    bHasBridge = true;
    Channels->Update.Reset();
    Channels->FollowSession();
}

void UFFXChannelSubsystem::ReceiveUpdate(uint32 FrameId)
{
    Channels->Update = FrameId;
    Channels->RefreshIncoming();
}

void UFFXChannelSubsystem::SendPending()
{
    Channels->Flush();
}

int32 UFFXChannelSubsystem::GetStoredVersion(const FString& Name, const FString& Key)
{
    const FFFXIncomingChannel* Channel = Channels->Incoming(Name);
    return Channel ? Channel->GetStoredVersion(Key) : 0;
}

TArray<FString> UFFXChannelSubsystem::GetStoredKeys(const FString& Name)
{
    const FFFXIncomingChannel* Channel = Channels->Incoming(Name);
    return Channel ? Channel->GetStoredKeys() : TArray<FString>();
}

void UFFXChannelSubsystem::ClearState(const FString& Name)
{
    if (FFFXOutgoingChannel* Channel = Channels->FindOutgoing(Name)) Channel->Clear();
}

FString UFFXChannelSubsystem::Describe(const FString& Name)
{
    TArray<FString> Ways;
    if (FFFXIncomingChannel* Channel = Channels->Incoming(Name)) Ways.Add(Channel->Describe());
    if (const FFFXOutgoingChannel* Channel = Channels->FindOutgoing(Name)) Ways.Add(Channel->Describe());
    if (!Ways.IsEmpty()) return FString::Join(Ways, TEXT("\n"));
    return Channels->Ffx.GetSession() == 0 ? TEXT("FFX isn't running") : TEXT("nothing sends it");
}

bool UFFXChannelSubsystem::ReadState(const FString& Name, const UScriptStruct& Struct, void* Out)
{
    FFFXIncomingChannel* Channel = Channels->Incoming(Name);
    return Channel && Channel->ReadState(Struct, Out);
}

int32 UFFXChannelSubsystem::ReadMoments(const FString& Name, const UScriptStruct& Struct, TFunctionRef<void*(int32)> Resize)
{
    FFFXIncomingChannel* Channel = Channels->Incoming(Name);
    return Channel && Channels->Update ? Channel->ReadMoments(*Channels->Update, Struct, Resize) : 0;
}

bool UFFXChannelSubsystem::ReadStored(const FString& Name, const FString& Key, const UScriptStruct& Struct, void* Out)
{
    FFFXIncomingChannel* Channel = Channels->Incoming(Name);
    return Channel && Channel->ReadStored(Key, Struct, Out);
}

void UFFXChannelSubsystem::WriteState(const FString& Name, const UScriptStruct& Struct, const void* Value)
{
    if (FFFXOutgoingChannel* Channel = Channels->Outgoing(Name, EFFXChannelKind::State, Struct)) Channel->Set(Value);
}

bool UFFXChannelSubsystem::WriteMessage(const FString& Name, const UScriptStruct& Struct, const void* Message)
{
    FFFXOutgoingChannel* Channel = Channels->Outgoing(Name, EFFXChannelKind::Messages, Struct);
    if (!Channel || Channels->Ffx.GetSession() == 0) return false;

    Channel->Add(Message);
    return true;
}

// Bot: Blueprint calls the thunks below in place of these.
bool UFFXChannelSubsystem::K2_GetState(const FString& Name, int32& Value) { checkNoEntry(); return false; }
int32 UFFXChannelSubsystem::K2_GetMoments(const FString& Name, TArray<int32>& Moments) { checkNoEntry(); return 0; }
bool UFFXChannelSubsystem::K2_GetStored(const FString& Name, const FString& Key, int32& Value) { checkNoEntry(); return false; }
void UFFXChannelSubsystem::K2_SetState(const FString& Name, const int32& Value) { checkNoEntry(); }
bool UFFXChannelSubsystem::K2_Send(const FString& Name, const int32& Message) { checkNoEntry(); return false; }

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_GetState)
{
    P_GET_PROPERTY(FStrProperty, Name);
    const FStructArgument Value = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    *static_cast<bool*>(RESULT_PARAM) = Value.Struct && P_THIS->ReadState(Name, *Value.Struct, Value.Value);
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_GetStored)
{
    P_GET_PROPERTY(FStrProperty, Name);
    P_GET_PROPERTY(FStrProperty, Key);
    const FStructArgument Value = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    *static_cast<bool*>(RESULT_PARAM) = Value.Struct && P_THIS->ReadStored(Name, Key, *Value.Struct, Value.Value);
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_SetState)
{
    P_GET_PROPERTY(FStrProperty, Name);
    const FStructArgument Value = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    if (Value.Struct) P_THIS->WriteState(Name, *Value.Struct, Value.Value);
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_Send)
{
    P_GET_PROPERTY(FStrProperty, Name);
    const FStructArgument Message = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    *static_cast<bool*>(RESULT_PARAM) = Message.Struct && P_THIS->WriteMessage(Name, *Message.Struct, Message.Value);
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_GetMoments)
{
    P_GET_PROPERTY(FStrProperty, Name);
    Stack.MostRecentProperty = nullptr;
    Stack.MostRecentPropertyAddress = nullptr;
    Stack.StepCompiledIn<FArrayProperty>(nullptr);
    const FArrayProperty* Array = CastField<FArrayProperty>(Stack.MostRecentProperty);
    void* Address = Stack.MostRecentPropertyAddress;
    P_FINISH;
    P_NATIVE_BEGIN;
    int32 Count = 0;
    if (Array && Address)
    {
        FScriptArrayHelper Moments(Array, Address);
        Moments.EmptyValues();
        if (const FStructProperty* Element = CastField<FStructProperty>(Array->Inner))
        {
            Count = P_THIS->ReadMoments(Name, *Element->Struct, [&Moments](int32 Num) -> void* { Moments.Resize(Num); return Num > 0 ? Moments.GetRawPtr() : nullptr; });
        }
    }
    *static_cast<int32*>(RESULT_PARAM) = Count;
    P_NATIVE_END;
}
