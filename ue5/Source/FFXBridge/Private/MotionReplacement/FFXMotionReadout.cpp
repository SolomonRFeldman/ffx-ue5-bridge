#include "MotionReplacement/FFXMotionReadout.h"

#include "Animation/AnimSequenceBase.h"
#include "CharacterAnimation/Motion/FFXActorClip.h"
#include "CharacterAnimation/Motion/FFXMotionKey.h"
#include "CharacterAnimation/Motion/FFXMotionNameTable.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "Debug/DebugDrawService.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorAnimation.h"
#include "GameState/FFXActorSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMotionReadout)

namespace
{
    TAutoConsoleVariable<bool> CVarShowMotions(
        TEXT("ffx.ShowMotions"), false,
        TEXT("Writes the FFX motion each actor plays over it, the frame it is at and how many it has, and the animation replacing it. Motion keys are what an FFX Motion Set lists."));

    constexpr double HeadHeight = 200.0;
}

bool UFFXMotionReadout::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXMotionReadout::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    DrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &UFFXMotionReadout::Draw));
}

void UFFXMotionReadout::Deinitialize()
{
    UDebugDrawService::Unregister(DrawHandle);
    Super::Deinitialize();
}

void UFFXMotionReadout::Draw(UCanvas* Canvas, APlayerController* PlayerController)
{
    if (!CVarShowMotions.GetValueOnGameThread() || !Canvas) return;

    const UFFXActorSubsystem* Actors = GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    if (!Actors) return;

    for (const UFFXActor* Actor : Actors->GetActors())
    {
        const FFFXActorClipRecord* Clip = Actor->FindClip();
        if (!Clip || !Actor->IsVisible()) continue;

        const FVector Screen = Canvas->Project(Actor->GetTransform().GetLocation() + FVector::UpVector * HeadHeight, false);
        if (Screen.Z <= 0.0) continue;

        FString Line = FString::Printf(TEXT("%s %s  frame %d of %d"), *FFXMotionKey::Of(Clip->Start.MotionId), *NameOf(Clip->Start.MotionId),
                                       Clip->Start.MotionOffset + FMath::FloorToInt32(Clip->Shown.Frame), Clip->Start.MotionFrames);
        const UAnimSequenceBase* Animation = Actor->GetAnimation()->GetReplacement();
        if (Animation) Line += TEXT("  ") + Animation->GetName();

        Canvas->SetDrawColor(Animation ? FColor::Green : FColor::White);
        Canvas->DrawText(GEngine->GetMediumFont(), Line, Screen.X, Screen.Y);
    }
}

FString UFFXMotionReadout::NameOf(int32 MotionId)
{
    if (!Names)
    {
        Names = MakeShared<FFFXMotionNameTable>();
        FString Error;
        if (!Names->Load(FFXExtractPaths::MotionNames(), Error)) UE_LOG(LogTemp, Warning, TEXT("[motions] no motion names: %s"), *Error);
    }
    return Names->Find(MotionId);
}
