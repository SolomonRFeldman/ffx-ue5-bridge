#include "Effects/FFXEffectStreamSubsystem.h"

#include "Effects/FFXEffectDrawCollector.h"
#include "Compositor/FFXLayerCompositor.h"
#include "Effects/FFXEffectTextureCache.h"
#include "SceneViewExtension.h"

namespace
{
    constexpr int32 kTicksBetweenTexturePrunes = 300;
}

void UFFXEffectStreamSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    TextureCache = NewObject<UFFXEffectTextureCache>(this);
}

void UFFXEffectStreamSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    Stream = MakeUnique<FFXEffectFrameStream>();

    // Bot: FSceneViewExtensions registers itself with the engine on construction and draws for every
    // view; this subsystem only feeds it.
    if (!Compositor.IsValid())
    {
        Compositor = FSceneViewExtensions::NewExtension<FFXLayerCompositor>();
    }
}

void UFFXEffectStreamSubsystem::Deinitialize()
{
    Stream.Reset();
    Compositor.Reset();

    Super::Deinitialize();
}

void UFFXEffectStreamSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Bot: An effect texture reaches no material, so nothing releases it on a material's behalf.
    if (TextureCache && ++TicksSinceTexturePrune >= kTicksBetweenTexturePrunes)
    {
        TicksSinceTexturePrune = 0;
        TextureCache->PruneUnreferenced();
    }
}

void UFFXEffectStreamSubsystem::SetFrameComposition(FFXFrameComposition&& Composition)
{
    if (!Compositor.IsValid()) return;

    Compositor->SetFrame(MoveTemp(Composition), MoveTemp(TakenEffects));
    TakenEffects.Reset();
}

bool UFFXEffectStreamSubsystem::TryTakeEffects(uint32 FrameId)
{
    if (!Stream.IsValid() || FrameId == 0 || FrameId == EffectsFrameId) return true;

    FFXEffectFrameStream::FFrame Frame;
    const FFXEffectFrameStream::ETake Take = Stream->TakeFrame(FrameId, Frame);
    if (Take == FFXEffectFrameStream::ETake::Pending) return false;

    EffectsFrameId = FrameId;
    if (Take == FFXEffectFrameStream::ETake::Lost)
    {
        if (++FramesLost % 300 == 1)
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [effects] frame %u's effects were lost before UE5 read them; it shows none (%d so far)"),
                FrameId, FramesLost);
        }
        TakenEffects = FFXEffectRenderer::FFrameData();
        return true;
    }

    if (Frame.bHasCamera) StreamCamera.Read(Frame.CameraBlock);
    TakenEffects = FFXEffectDrawCollector::Collect(Frame, StreamCamera, TextureCache);
    return true;
}
