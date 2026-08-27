#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SceneCapture/FFXEffectFrameStream.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "FFXEffectStreamSubsystem.generated.h"

class UFFXEffectTextureCache;
class FFXCrossFade;
class FFXFrozenFrame;
class FFXScreenCover;

// Bot: Polls FFX's captured draw stream and hands each frame to FFXEffectRenderer, which composites
// the effect, backdrop and shadow batches. Plugin machinery rather than level content, so a level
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
    FFXCrossFade* GetCrossFade() const;
    FFXFrozenFrame* GetFrozenFrame() const;
    FFXScreenCover* GetScreenCover() const;

    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXEffectStreamSubsystem, STATGROUP_Tickables);
    }

private:
    UPROPERTY(Transient)
    TObjectPtr<UFFXEffectTextureCache> TextureCache;

    FFXStreamCamera StreamCamera;

    // Bot: Registered once; the renderer lives on the engine's view-extension list, not here.
    TSharedPtr<class FFXEffectRenderer, ESPMode::ThreadSafe> EffectRenderer;

    TUniquePtr<FFXEffectFrameStream> Stream;

    int32 TicksSinceTexturePrune = 0;
};
