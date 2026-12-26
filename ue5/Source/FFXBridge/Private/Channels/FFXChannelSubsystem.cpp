#include "Channels/FFXChannelSubsystem.h"

#include "Blueprint/BlueprintExceptionInfo.h"
#include "Channels/FFXChannels.h"
#include "Channels/FFXChannelText.h"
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
    Channels->BeginFrame();
}

void UFFXChannelSubsystem::ReceiveFromFfx()
{
    Channels->ReceiveFromFfx();
}

void UFFXChannelSubsystem::SendToFfx()
{
    Channels->SendToFfx();
}

FString UFFXChannelSubsystem::Describe(const FString& Name)
{
    TArray<FString> Ways;
    if (const FString Text = FFXChannelText::Describe(Channels->GetFfxSession(), Name); !Text.IsEmpty()) Ways.Add(TEXT("from FFX, ") + Text);
    if (const FString Text = FFXChannelText::Describe(Channels->GetOwnSession(), Name); !Text.IsEmpty()) Ways.Add(TEXT("to FFX, ") + Text);
    if (!Ways.IsEmpty()) return FString::Join(Ways, TEXT("\n"));
    return Channels->GetFfxSession() == 0 ? TEXT("FFX isn't running") : TEXT("nothing sends it");
}

TSharedRef<IFFXStateSender> UFFXChannelSubsystem::OpenStateSender(const FString& Name, const UScriptStruct& Struct) { return Channels->SendState(Name, Struct); }
TSharedRef<IFFXEventSender> UFFXChannelSubsystem::OpenEventSender(const FString& Name, const UScriptStruct& Struct) { return Channels->SendEvents(Name, Struct); }
TSharedRef<IFFXStoreSender> UFFXChannelSubsystem::OpenStoreSender(const FString& Name, const UScriptStruct& Struct) { return Channels->SendStore(Name, Struct); }
TSharedRef<IFFXStateReceiver> UFFXChannelSubsystem::OpenStateReceiver(const FString& Name, const UScriptStruct& Struct) { return Channels->ReceiveState(Name, Struct); }
TSharedRef<IFFXEventReceiver> UFFXChannelSubsystem::OpenEventReceiver(const FString& Name, const UScriptStruct& Struct) { return Channels->ReceiveEvents(Name, Struct); }
TSharedRef<IFFXStoreReceiver> UFFXChannelSubsystem::OpenStoreReceiver(const FString& Name, const UScriptStruct& Struct) { return Channels->ReceiveStore(Name, Struct); }

void UFFXChannelSubsystem::K2_ClearState(const FString& Name)
{
    if (const TSharedPtr<FFFXOutgoingChannel> Channel = Channels->FindSender(Name, EFFXChannelKind::State)) StaticCastSharedPtr<FFFXOutgoingState>(Channel)->Clear();
}

void UFFXChannelSubsystem::K2_RemoveStored(const FString& Name, const FString& Key)
{
    if (const TSharedPtr<FFFXOutgoingChannel> Channel = Channels->FindSender(Name, EFFXChannelKind::Store)) StaticCastSharedPtr<FFFXOutgoingStore>(Channel)->Remove(Key);
}

TArray<FString> UFFXChannelSubsystem::K2_GetStoredKeys(const FString& Name)
{
    return Channels->GetStoredKeys(Name);
}

// Bot: Blueprint calls the thunks below in place of these.
void UFFXChannelSubsystem::K2_SetState(const FString& Name, const int32& Value) { checkNoEntry(); }
bool UFFXChannelSubsystem::K2_SendEvent(const FString& Name, const int32& Event) { checkNoEntry(); return false; }
void UFFXChannelSubsystem::K2_SetStored(const FString& Name, const FString& Key, const int32& Piece) { checkNoEntry(); }
bool UFFXChannelSubsystem::K2_GetState(const FString& Name, int32& Value) { checkNoEntry(); return false; }
int32 UFFXChannelSubsystem::K2_GetEvents(const FString& Name, TArray<int32>& Events) { checkNoEntry(); return 0; }
bool UFFXChannelSubsystem::K2_GetStored(const FString& Name, const FString& Key, int32& Piece) { checkNoEntry(); return false; }

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_SetState)
{
    P_GET_PROPERTY(FStrProperty, Name);
    const FStructArgument Value = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    if (Value.Struct) P_THIS->Channels->SendState(Name, *Value.Struct)->Set(Value.Value);
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_SendEvent)
{
    P_GET_PROPERTY(FStrProperty, Name);
    const FStructArgument Event = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    *static_cast<bool*>(RESULT_PARAM) = Event.Struct && P_THIS->Channels->SendEvents(Name, *Event.Struct)->Send(Event.Value);
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_SetStored)
{
    P_GET_PROPERTY(FStrProperty, Name);
    P_GET_PROPERTY(FStrProperty, Key);
    const FStructArgument Piece = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    if (Piece.Struct) P_THIS->Channels->SendStore(Name, *Piece.Struct)->Set(Key, Piece.Value);
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_GetState)
{
    P_GET_PROPERTY(FStrProperty, Name);
    const FStructArgument Value = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    bool bFound = false;
    if (Value.Struct)
    {
        const TSharedRef<FFFXIncomingState> Channel = P_THIS->Channels->ReceiveState(Name, *Value.Struct);
        P_THIS->Channels->Catch(*Channel);
        bFound = Channel->TryGet(Value.Value);
    }
    *static_cast<bool*>(RESULT_PARAM) = bFound;
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_GetStored)
{
    P_GET_PROPERTY(FStrProperty, Name);
    P_GET_PROPERTY(FStrProperty, Key);
    const FStructArgument Piece = StepStruct(Stack);
    P_FINISH;
    P_NATIVE_BEGIN;
    bool bFound = false;
    if (Piece.Struct)
    {
        const TSharedRef<FFFXIncomingStore> Channel = P_THIS->Channels->ReceiveStore(Name, *Piece.Struct);
        P_THIS->Channels->Catch(*Channel);
        bFound = Channel->TryGet(Key, Piece.Value);
    }
    *static_cast<bool*>(RESULT_PARAM) = bFound;
    P_NATIVE_END;
}

DEFINE_FUNCTION(UFFXChannelSubsystem::execK2_GetEvents)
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
    const FStructProperty* Element = Array && Address ? CastField<FStructProperty>(Array->Inner) : nullptr;
    if (Element)
    {
        const TSharedRef<FFFXIncomingEvents> Channel = P_THIS->Channels->ReceiveEvents(Name, *Element->Struct);
        P_THIS->Channels->Catch(*Channel);
        Count = Channel->GetCurrentCount();
        FScriptArrayHelper Events(Array, Address);
        Events.EmptyValues();
        Events.Resize(Count);
        if (Count > 0) Element->Struct->CopyScriptStruct(Events.GetRawPtr(), Channel->GetCurrent().GetData(), Count);
    }
    *static_cast<int32*>(RESULT_PARAM) = Count;
    P_NATIVE_END;
}
