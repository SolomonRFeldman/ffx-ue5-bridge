#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Effects/FFXEffectRenderer.h"
#include "SceneCapture/FFXEffectFrameStream.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "FFXEffectStreamSubsystem.generated.h"

class UFFXEffectTextureCache;
struct FFXFrameComposition;

// Bot: Takes the effects of the FFX frame UE5 composes from FFX's captured draw stream and hands them, with the frame's
// layers, to FFXLayerCompositor, which draws them in FFX's order. Plugin machinery rather than level content, so a level
// cannot forget it; nothing here draws geometry - world geometry arrives as mirrored pixels.
UCLASS()
class FFXBRIDGE_API UFFXEffectStreamSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
    {
        return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
    }

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    virtual void Tick(float DeltaTime) override;

    // Bot: False while frame FrameId of FFX session Session is still on its way; true once its effects are taken, or
    // when none can come (a lost frame, or no session yet, shows none).
    bool TryTakeEffects(uint32 Session, uint32 FrameId);

    // Bot: The FFX layers to compose over UE5's world this frame, with the effects taken since the last.
    void SetFrameComposition(FFXFrameComposition&& Composition);

    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXEffectStreamSubsystem, STATGROUP_Tickables);
    }

private:
    // Bot: A restarted FFX publishes under a new session, so the stream and textures are reopened under it.
    void Follow(uint32 Session);

    UPROPERTY(Transient)
    TObjectPtr<UFFXEffectTextureCache> TextureCache;

    FFXStreamCamera StreamCamera;

    // Bot: Registered once; the compositor lives on the engine's view-extension list, not here.
    TSharedPtr<class FFXLayerCompositor, ESPMode::ThreadSafe> Compositor;

    TUniquePtr<FFXEffectFrameStream> Stream;
    uint32 StreamSession = 0;

    TOptional<FFXEffectRenderer::FFrameData> TakenEffects;
    uint32 EffectsFrameId = 0;
    int32 FramesLost = 0;

    int32 TicksSinceTexturePrune = 0;
};
