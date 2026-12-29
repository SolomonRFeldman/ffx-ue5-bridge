#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXShownScene.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sync/FFXMirrorReadTracker.h"
#include "FFXEffectStreamSubsystem.generated.h"

class FFXLayerCompositor;
class UFFXMirrorTexture;

// Bot: Tells FFXLayerCompositor, which draws FFX's layers and effects on the render thread, which FFX frame UE5 shows, and
// holds the textures that frame's mirrored scene shows through. Plugin machinery rather than level content, so a level
// cannot forget it.
UCLASS()
class FFXBRIDGE_API UFFXEffectStreamSubsystem : public UWorldSubsystem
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

    // Bot: Once per UE5 frame, as soon as it picks the FFX frame it shows.
    void ShowFrame(uint32 FrameId, const FVector2f& DepthMapping, float DeltaSeconds);

    // Bot: Whether FFX's own interface, such as its map, shows over the game.
    void SetInterfaceShown(bool bShown) { bInterfaceShown = bShown; }

    // Bot: The FFX session last drawn; 0 before any.
    uint32 GetShownSession() const;

    // Bot: Adds the FFX frames the GPU may still read.
    void AddHeldMirrorFrames(FFXMirrorReadTracker::FHeldFrames& Frames) const;

    UFFXMirrorTexture* GetSceneTexture(EFFXSceneTexture Kind) const { return SceneTextures[static_cast<int32>(Kind)]; }
    TSharedRef<const FFXShownScene> GetShownScene() const { return ShownScene; }

private:
    // Bot: Once everything has ticked, so the bodies UE5 shows are where this frame draws them.
    void KeepEffectsOnBodies(UWorld* World, ELevelTick TickType, float DeltaSeconds);

    bool bInterfaceShown = true;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXMirrorTexture>> SceneTextures;

    TSharedRef<FFXShownScene> ShownScene = MakeShared<FFXShownScene>();

    FDelegateHandle PostActorTickHandle;
    bool bShiftsEffects = false;

    // Bot: Registered once; the compositor lives on the engine's view-extension list, not here.
    TSharedPtr<FFXLayerCompositor, ESPMode::ThreadSafe> Compositor;
};
