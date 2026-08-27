#include "Effects/FFXEffectStreamSubsystem.h"

#include "Effects/FFXEffectDrawCollector.h"
#include "Effects/FFXEffectRenderer.h"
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
    if (!EffectRenderer.IsValid())
    {
        EffectRenderer = FSceneViewExtensions::NewExtension<FFXEffectRenderer>();
    }

}

void UFFXEffectStreamSubsystem::Deinitialize()
{
    Stream.Reset();
    EffectRenderer.Reset();

    Super::Deinitialize();
}

void UFFXEffectStreamSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!Stream.IsValid())
    {
        return;
    }

    FFXEffectFrameStream::FFrame Frame;
    if (!Stream->Poll(Frame))
    {
        return;
    }

    if (Frame.bHasCamera)
    {
        StreamCamera.Read(Frame.CameraBlock);
    }

    if (EffectRenderer.IsValid())
    {
        EffectRenderer->SetFrameData(
            FFXEffectDrawCollector::Collect(Frame, StreamCamera, TextureCache));
    }

    // Bot: An effect texture reaches no material, so nothing releases it on a material's behalf.
    if (TextureCache && ++TicksSinceTexturePrune >= kTicksBetweenTexturePrunes)
    {
        TicksSinceTexturePrune = 0;
        TextureCache->PruneUnreferenced();
    }
}

FFXCrossFade* UFFXEffectStreamSubsystem::GetCrossFade() const
{
    return EffectRenderer.IsValid() ? &EffectRenderer->GetCrossFade() : nullptr;
}

FFXFrozenFrame* UFFXEffectStreamSubsystem::GetFrozenFrame() const
{
    return EffectRenderer.IsValid() ? &EffectRenderer->GetFrozenFrame() : nullptr;
}

FFXScreenCover* UFFXEffectStreamSubsystem::GetScreenCover() const
{
    return EffectRenderer.IsValid() ? &EffectRenderer->GetScreenCover() : nullptr;
}
