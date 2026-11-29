#include "Compositor/FFXFrameLayerSource.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXMirrorRing.h"
#include "UiCapture/FFXMirrorTextureImporter.h"

namespace
{
    const TCHAR* LayerSharedNameBase = TEXT("FFX_UE5_FrameLayer");

    constexpr uint32 MirrorWidth  = 2560;
    constexpr uint32 MirrorHeight = 1440;

    constexpr float FfxFramesPerSecond = 30.0f;
    constexpr double AcquireRetrySeconds = 3.0;

    const FFXFrameLayer* NthOfKind(const FFXFrameLayerList& List, EFFXFrameLayerKind Kind, int32 Ordinal)
    {
        for (int32 Index = 0; Index < List.Count; ++Index)
        {
            if (List.Layers[Index].Kind != Kind) continue;
            if (Ordinal-- == 0) return &List.Layers[Index];
        }
        return nullptr;
    }

    int32 CountOfKind(const FFXFrameLayerList& List, EFFXFrameLayerKind Kind)
    {
        int32 Count = 0;
        for (int32 Index = 0; Index < List.Count; ++Index)
        {
            if (List.Layers[Index].Kind == Kind) ++Count;
        }
        return Count;
    }

    bool IsSameColour(const FFXFrameLayer& Before, const FFXFrameLayer& Now)
    {
        return Before.ColourBlend == Now.ColourBlend
            && Before.Source == Now.Source
            && Before.Colour.R == Now.Colour.R
            && Before.Colour.G == Now.Colour.G
            && Before.Colour.B == Now.Colour.B;
    }

    bool PaintsColour(EFFXFrameLayerKind Kind)
    {
        return Kind == EFFXFrameLayerKind::Fade || Kind == EFFXFrameLayerKind::Transition || Kind == EFFXFrameLayerKind::Blend
            || Kind == EFFXFrameLayerKind::Brightness;
    }

    void WarnUnmappedBlend(uint8 ColourBlend)
    {
        static bool bWarned = false;
        if (ColourBlend != EFFXFadeBlend::Second || bWarned) return;

        bWarned = true;
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: fade with FFX blend 2 drawn as alpha blend; its real blend is not mapped"));
    }
}

void FFXFrameLayerSource::Close()
{
    LayerChannel.Close();
    LayerTextures.Empty();
    bHaveShown = false;
}

EFFXFrameTake FFXFrameLayerSource::TryTake(uint32 FrameId)
{
    if (!LayerChannel.IsOpen() || (bHaveShown && Shown.FrameId == FrameId) || (bHaveTaken && Taken.FrameId == FrameId))
    {
        return EFFXFrameTake::Taken;
    }

    bHaveTaken = LayerChannel.TryGet(FrameId, Taken);
    if (bHaveTaken) return EFFXFrameTake::Taken;
    return LayerChannel.HasPassed(FrameId) ? EFFXFrameTake::Lost : EFFXFrameTake::Pending;
}

void FFXFrameLayerSource::ShowTaken()
{
    if (!bHaveTaken) return;

    if (!LayerChannel.TryGet(Taken.FrameId - 1, ShownBefore)) ShownBefore = FFXFrameLayerList();

    Shown = MoveTemp(Taken);
    bHaveTaken = false;
    bHaveShown = true;
    bShownFresh = true;
}

FFXFrameComposition FFXFrameLayerSource::Compose(float DeltaSeconds, double NowSeconds)
{
    RetryAcquire(NowSeconds);
    SecondsSinceShown = bShownFresh ? 0.0f : SecondsSinceShown + DeltaSeconds;
    bShownFresh = false;

    FFXFrameComposition Composition;
    if (!bHaveShown) return Composition;

    const int32 Slot = FFXMirrorRing::SlotOf(Shown.FrameId);
    TMap<EFFXFrameLayerKind, int32> OrdinalOfKind;

    Composition.FrameId = Shown.FrameId;
    Composition.bShowsWorld = ShowsWorld(Shown);
    Composition.FfxFramesPerStep = Composition.bShowsWorld ? FMath::Max(DeltaSeconds, 0.0f) * FfxFramesPerSecond : 1.0f;

    for (int32 Index = 0; Index < Shown.Count; ++Index)
    {
        const FFXFrameLayer& Layer = Shown.Layers[Index];

        FFXComposedLayer& Composed = Composition.Layers.AddDefaulted_GetRef();
        Composed.Kind        = Layer.Kind;
        Composed.Run         = Layer.Run;
        Composed.Source      = Layer.Source;
        Composed.Destination = Layer.Destination;
        Composed.Sampling    = Layer.Sampling;

        if (Layer.Texture != FFXFrameLayer::NoTexture)
        {
            Composed.Texture = LayerTexture(Layer.Texture, Slot);
        }
        else if (PaintsColour(Layer.Kind))
        {
            if (Layer.Kind == EFFXFrameLayerKind::Fade) WarnUnmappedBlend(Layer.ColourBlend);
            Composed.Colour = RampedColour(Layer, OrdinalOfKind.FindOrAdd(Layer.Kind)++);
            Composed.bAdditiveColour = Layer.ColourBlend == EFFXFadeBlend::Additive;
        }
    }

    return Composition;
}

// Bot: FFX steps a fade, the swirl's veil and Blendframe's weight once per frame; UE5 runs each on between FFX's frames
// at the rate of the last step, so it ramps smoothly at UE5's frame rate and lands on FFX's next value. UE5's additive
// blend adds the colour at alpha's strength, as FFX's quad alpha is the fade's strength in every blend.
FLinearColor FFXFrameLayerSource::RampedColour(const FFXFrameLayer& Layer, int32 OrdinalOfKind) const
{
    float Alpha = Layer.Colour.A;

    // Bot: Layers pair by position among their kind only while both frames draw the same number of that kind, and only
    // as the same colour.
    const bool bPairs = CountOfKind(ShownBefore, Layer.Kind) == CountOfKind(Shown, Layer.Kind);
    const FFXFrameLayer* Before = bPairs ? NthOfKind(ShownBefore, Layer.Kind, OrdinalOfKind) : nullptr;
    if (Before && IsSameColour(*Before, Layer))
    {
        const float StepPerFrame = Alpha - Before->Colour.A;
        Alpha += StepPerFrame * FMath::Clamp(SecondsSinceShown * FfxFramesPerSecond, 0.0f, 1.0f);
    }

    return FLinearColor(Layer.Colour.R, Layer.Colour.G, Layer.Colour.B, FMath::Clamp(Alpha, 0.0f, 1.0f));
}

// Bot: UE5's world shows only where it renders FFX's scene; any other frame starts from FFX's black clear.
bool FFXFrameLayerSource::ShowsWorld(const FFXFrameLayerList& List)
{
    for (int32 Index = 0; Index < List.Count; ++Index)
    {
        const FFXFrameLayer& Layer = List.Layers[Index];
        if (Layer.Kind == EFFXFrameLayerKind::Scene && Layer.Texture == FFXFrameLayer::NoTexture) return true;
    }
    return false;
}

FTextureRHIRef FFXFrameLayerSource::LayerTexture(int32 Texture, int32 Slot) const
{
    const int32 Index = Texture * FFXMirrorRing::SlotCount + Slot;
    if (!LayerTextures.IsValidIndex(Index) || !LayerTextures[Index].IsValid()) return nullptr;
    return LayerTextures[Index]->GetExternalTextureRHI();
}

void FFXFrameLayerSource::RetryAcquire(double NowSeconds)
{
    const int32 Expected = FFXFrameLayerList::TextureCount * FFXMirrorRing::SlotCount;
    const bool bAllAcquired = LayerChannel.IsOpen() && LayerTextures.Num() == Expected
        && !LayerTextures.ContainsByPredicate([](const TStrongObjectPtr<UFFXMirrorTexture>& T) { return !T.IsValid(); });
    if (bAllAcquired) return;

    if (NowSeconds - LastAcquireAttemptSeconds < AcquireRetrySeconds) return;
    LastAcquireAttemptSeconds = NowSeconds;

    if (!LayerChannel.IsOpen()) LayerChannel.Open();

    LayerTextures.SetNum(Expected);
    for (int32 Texture = 0; Texture < FFXFrameLayerList::TextureCount; ++Texture)
    {
        AcquireRing(Texture);
    }
}

bool FFXFrameLayerSource::AcquireRing(int32 Texture)
{
    if (LayerTextures[Texture * FFXMirrorRing::SlotCount].IsValid()) return true;

    TArray<UFFXMirrorTexture*> Acquired;
    for (int32 Slot = 0; Slot < FFXMirrorRing::SlotCount; ++Slot)
    {
        const FFXMirrorTextureImporter Importer(
            FString::Printf(TEXT("%s%d_%d"), LayerSharedNameBase, Texture, Slot), MirrorWidth, MirrorHeight);
        UFFXMirrorTexture* Acquiring = Importer.TryAcquire(GetTransientPackage());
        if (!Acquiring) return false;
        Acquired.Add(Acquiring);
    }

    for (int32 Slot = 0; Slot < FFXMirrorRing::SlotCount; ++Slot)
    {
        LayerTextures[Texture * FFXMirrorRing::SlotCount + Slot].Reset(Acquired[Slot]);
    }
    return true;
}
