#include "GameHarness/FFXGameHarnessTraceSubsystem.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformFileManager.h"
#include "Replacement/FFXReplacementMap.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXGameHarnessTraceSubsystem)

namespace
{
    FString Vector(const FVector& V)
    {
        return FString::Printf(TEXT("[%.3f,%.3f,%.3f]"), V.X, V.Y, V.Z);
    }

    FString Quat(const FQuat& Q)
    {
        return FString::Printf(TEXT("[%.6f,%.6f,%.6f,%.6f]"), Q.X, Q.Y, Q.Z, Q.W);
    }

    const TCHAR* PlacementResultName(UFFXActorHub::EPlacementResult Result)
    {
        switch (Result)
        {
        case UFFXActorHub::EPlacementResult::Found:        return TEXT("found");
        case UFFXActorHub::EPlacementResult::NoFrame:      return TEXT("no_frame");
        case UFFXActorHub::EPlacementResult::FrameMissing: return TEXT("frame_missing");
        case UFFXActorHub::EPlacementResult::ActorGone:    return TEXT("actor_gone");
        }
        return TEXT("unknown");
    }

    // Bot: Replaced By classes per model path, as the ReplacementMap lists them.
    TMap<FString, int32> CountReplacedBy()
    {
        TMap<FString, int32> Counts;
        const UFFXReplacementMap* Map = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->GetMap();
        if (!Map) return Counts;

        for (const FFFXActorReplacement& Replacement : Map->ActorReplacements)
        {
            if (Replacement.bEnabled && !Replacement.ReplacedBy.IsNull()) ++Counts.FindOrAdd(Replacement.Model);
        }
        return Counts;
    }

    bool IsSameActor(const FFFXActorHandle& A, const FFFXActorHandle& B)
    {
        return A.Slot == B.Slot && A.Generation == B.Generation && A.ModelId == B.ModelId;
    }

    FString DescribeSpawned(const AActor& Actor)
    {
        const FTransform Transform = Actor.GetActorTransform();
        return FString::Printf(TEXT("{\"class\":\"%s\",\"loc\":%s,\"rot\":%s,\"hidden\":%s}"),
            *Actor.GetClass()->GetName(), *Vector(Transform.GetLocation()), *Quat(Transform.GetRotation()),
            Actor.IsHidden() ? TEXT("true") : TEXT("false"));
    }

    FString DescribePlacement(UFFXActorHub& Hub, const FFFXActorHandle& Handle)
    {
        FFFXActorPlacementState Placement;
        const UFFXActorHub::EPlacementResult Result = Hub.GetPlacement(Handle, Placement);
        if (Result != UFFXActorHub::EPlacementResult::Found)
        {
            return FString::Printf(TEXT("{\"result\":\"%s\"}"), PlacementResultName(Result));
        }
        return FString::Printf(TEXT("{\"result\":\"found\",\"frame\":%u,\"loc\":%s,\"rot\":%s,\"drawn\":%s}"),
            Placement.FrameId, *Vector(Placement.Transform.GetLocation()), *Quat(Placement.Transform.GetRotation()),
            Placement.bDrawn ? TEXT("true") : TEXT("false"));
    }
}

bool UFFXGameHarnessTraceSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)
        && !FPlatformMisc::GetEnvironmentVariable(FFXGameHarnessTraceChannel::LaunchFlag).IsEmpty();
}

bool UFFXGameHarnessTraceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXGameHarnessTraceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UFFXActorHub>();

    if (!Channel.Open())
    {
        UE_LOG(LogTemp, Warning, TEXT("[game-harness-trace] can't open %s; ffx-game-harness traces are off for this play session"), FFXGameHarnessTraceChannel::Name);
        return;
    }
    TickEndHandle = FWorldDelegates::OnWorldTickEnd.AddUObject(this, &UFFXGameHarnessTraceSubsystem::OnWorldTickEnd);
}

void UFFXGameHarnessTraceSubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldTickEnd.Remove(TickEndHandle);
    Stop();
    Super::Deinitialize();
}

void UFFXGameHarnessTraceSubsystem::OnWorldTickEnd(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld()) return;

    FString Path;
    if (Channel.TryTakeRequest(Path))
    {
        Stop();
        Channel.Acknowledge(Path.IsEmpty() || Start(Path));
    }

    if (!File) return;

    UFFXActorHub& Hub = *World->GetSubsystem<UFFXActorHub>();
    if (Hub.GetTick() == LastTracedTick) return;

    LastTracedTick = Hub.GetTick();
    WriteTick(Hub);
}

bool UFFXGameHarnessTraceSubsystem::Start(const FString& Path)
{
    File.Reset(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*Path));
    LastTracedTick = 0;
    UE_LOG(LogTemp, Log, TEXT("[game-harness-trace] tracing to %s: %s"), *Path, File ? TEXT("open") : TEXT("FAILED to open"));
    return File.IsValid();
}

void UFFXGameHarnessTraceSubsystem::Stop()
{
    if (!File) return;

    File->Flush();
    File.Reset();
    UE_LOG(LogTemp, Log, TEXT("[game-harness-trace] trace closed"));
}

void UFFXGameHarnessTraceSubsystem::WriteTick(UFFXActorHub& Hub)
{
    TArray<TPair<FFFXActorHandle, const AActor*>> Bound;
    for (const AActor* Actor : TActorRange<AActor>(GetWorld()))
    {
        const FFFXActorHandle Handle = Hub.GetBoundActor(Actor);
        if (Handle.IsSet()) Bound.Emplace(Handle, Actor);
    }

    TArray<FString> Listed;
    for (const TPair<FString, int32>& Model : CountReplacedBy())
    {
        for (const FFFXActorHandle& Handle : Hub.GetActorsWithModel(Model.Key))
        {
            TArray<FString> Spawned;
            for (const TPair<FFFXActorHandle, const AActor*>& Actor : Bound)
            {
                if (IsSameActor(Actor.Key, Handle)) Spawned.Add(DescribeSpawned(*Actor.Value));
            }
            Listed.Add(FString::Printf(TEXT("{\"slot\":%d,\"model\":%u,\"gen\":%u,\"replaced_by\":%d,\"spawned\":[%s],\"placement\":%s}"),
                Handle.Slot, Handle.ModelId, Handle.Generation, Model.Value,
                *FString::Join(Spawned, TEXT(",")), *DescribePlacement(Hub, Handle)));
        }
    }

    const FString Line = FString::Printf(TEXT("{\"tick\":%lld,\"listed\":[%s]}\n"), Hub.GetTick(), *FString::Join(Listed, TEXT(",")));

    const FTCHARToUTF8 Utf8(*Line);
    File->Write(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}
