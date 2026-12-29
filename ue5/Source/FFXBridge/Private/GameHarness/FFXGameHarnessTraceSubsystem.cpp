#include "GameHarness/FFXGameHarnessTraceSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "HAL/PlatformFileManager.h"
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

    // Bot: Replaced By classes per model path, as the merged stand-ins list them.
    TMap<FString, int32> CountReplacedBy()
    {
        TMap<FString, int32> Counts;
        for (const FFFXActorStandIn& Replacement : UFFXReplacementSubsystem::Get().GetActorReplacements())
        {
            if (!Replacement.ReplacedBy.IsNull()) ++Counts.FindOrAdd(Replacement.Model);
        }
        return Counts;
    }

    FString DescribeSpawned(const AActor& Actor)
    {
        const FTransform Transform = Actor.GetActorTransform();
        return FString::Printf(TEXT("{\"class\":\"%s\",\"loc\":%s,\"rot\":%s,\"hidden\":%s}"),
            *Actor.GetClass()->GetName(), *Vector(Transform.GetLocation()), *Quat(Transform.GetRotation()),
            Actor.IsHidden() ? TEXT("true") : TEXT("false"));
    }

    FString DescribePlacement(const UFFXActor& FfxActor)
    {
        FFFXActorPlacementState Placement;
        if (!FfxActor.TryGetPlacement(Placement)) return TEXT("{\"result\":\"actor_gone\"}");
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
    Collection.InitializeDependency<UFFXActorSubsystem>();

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

    const UFFXActorSubsystem& Actors = *World->GetSubsystem<UFFXActorSubsystem>();
    if (Actors.GetTick() == LastTracedTick) return;

    LastTracedTick = Actors.GetTick();
    WriteTick(Actors);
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

void UFFXGameHarnessTraceSubsystem::WriteTick(const UFFXActorSubsystem& Actors)
{
    TArray<TPair<const UFFXActor*, const AActor*>> Bound;
    for (const AActor* Actor : TActorRange<AActor>(GetWorld()))
    {
        if (const UFFXActor* FfxActor = Actors.GetActorOf(Actor)) Bound.Emplace(FfxActor, Actor);
    }

    TArray<FString> Listed;
    for (const TPair<FString, int32>& Model : CountReplacedBy())
    {
        for (const UFFXActor* FfxActor : Actors.GetActorsWithModel(Model.Key))
        {
            TArray<FString> Spawned;
            for (const TPair<const UFFXActor*, const AActor*>& Actor : Bound)
            {
                if (Actor.Key == FfxActor) Spawned.Add(DescribeSpawned(*Actor.Value));
            }
            Listed.Add(FString::Printf(TEXT("{\"slot\":%d,\"model\":%u,\"gen\":%u,\"replaced_by\":%d,\"spawned\":[%s],\"placement\":%s}"),
                FfxActor->GetSlot(), FfxActor->GetModelId(), FfxActor->GetUniqueID(), Model.Value,
                *FString::Join(Spawned, TEXT(",")), *DescribePlacement(*FfxActor)));
        }
    }

    const FString Line = FString::Printf(TEXT("{\"tick\":%u,\"listed\":[%s]}\n"), Actors.GetTick(), *FString::Join(Listed, TEXT(",")));

    const FTCHARToUTF8 Utf8(*Line);
    File->Write(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}
