#include "Effects/FFXEffectStreamSubsystem.h"

#include "Compositor/FFXLayerCompositor.h"
#include "Engine/World.h"
#include "FFXMirrorTexture.h"
#include "GameState/FFXLevelEffect.h"
#include "GameState/FFXLevelSubsystem.h"
#include "RenderUtils.h"
#include "RenderingThread.h"
#include "SceneCapture/FFXDisplayInverse.h"
#include "SceneCapture/FFXSceneMirrorQuad.h"
#include "SceneViewExtension.h"
#include "TextureResource.h"

void UFFXEffectStreamSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    TArray<UTexture*> Followed;
    for (int32 Index = 0; Index < static_cast<int32>(EFFXSceneTexture::Count); ++Index)
    {
        UFFXMirrorTexture* Texture = NewObject<UFFXMirrorTexture>(this);
        Texture->SetWrapAddressing(true);
        Texture->SetExternalTextureRHI(GBlackTexture->TextureRHI, 1, 1);
        SceneTextures.Add(Texture);
        Followed.Add(Texture);
    }
    ShownScene->Follow(Followed);
}

void UFFXEffectStreamSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    // Bot: FSceneViewExtensions registers itself with the engine on construction and draws for every
    // view; this subsystem only feeds it.
    if (!Compositor.IsValid())
    {
        Compositor = FSceneViewExtensions::NewExtension<FFXLayerCompositor>(ShownScene);
    }
    PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &UFFXEffectStreamSubsystem::KeepEffectsOnBodies);
}

void UFFXEffectStreamSubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
    Compositor.Reset();

    Super::Deinitialize();
}

void UFFXEffectStreamSubsystem::ShowFrame(uint32 FrameId, const FVector2f& DepthMapping, float DeltaSeconds)
{
    if (!Compositor.IsValid()) return;

    const UFFXSceneMirrorSubsystem* Mirror = GetWorld()->GetSubsystem<UFFXSceneMirrorSubsystem>();
    const TSharedPtr<FFXDisplayInverse, ESPMode::ThreadSafe> Inverse = Mirror ? Mirror->GetDisplayInverse() : nullptr;
    const FFXDisplayInverseInputs InverseInputs = Inverse ? Inverse->GetInputs() : FFXDisplayInverseInputs();

    ENQUEUE_RENDER_COMMAND(FFXShowFrame)([Compositor = Compositor, FrameId, DepthMapping, InverseInputs, bInterfaceShown = bInterfaceShown, DeltaSeconds](FRHICommandListImmediate&)
    {
        Compositor->BeginFrame_RenderThread(FrameId, DepthMapping, InverseInputs, bInterfaceShown, DeltaSeconds);
    });
}

void UFFXEffectStreamSubsystem::KeepEffectsOnBodies(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld() || !Compositor.IsValid()) return;

    TMap<int32, FMatrix> Shifts;
    for (const UFFXLevelEffect* Effect : World->GetSubsystem<UFFXLevelSubsystem>()->GetEffects())
    {
        if (FTransform Shift; Effect->TryGetShiftOntoBody(Shift)) Shifts.Add(Effect->GetEntry(), Shift.ToMatrixNoScale());
    }
    if (Shifts.IsEmpty() && !bShiftsEffects) return;

    bShiftsEffects = !Shifts.IsEmpty();
    ENQUEUE_RENDER_COMMAND(FFXShiftEffects)([Compositor = Compositor, Shifts = MoveTemp(Shifts)](FRHICommandListImmediate&) mutable
    {
        Compositor->ShiftEffects_RenderThread(MoveTemp(Shifts));
    });
}

uint32 UFFXEffectStreamSubsystem::GetShownSession() const
{
    return Compositor.IsValid() ? Compositor->GetShownSession() : 0;
}

void UFFXEffectStreamSubsystem::AddHeldMirrorFrames(FFXMirrorReadTracker::FHeldFrames& Frames) const
{
    if (Compositor.IsValid()) Compositor->AddHeldMirrorFrames(Frames);
}
