#include "Realization/FFXTextureAlphaReader.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"
#include "ScreenPass.h"

namespace
{
    constexpr int32 MaxReadSize = 256;

    int32 Wrapped(float Coordinate, int32 Size)
    {
        return FMath::Clamp(FMath::FloorToInt32(FMath::Frac(Coordinate) * Size), 0, Size - 1);
    }
}

float FFFXTextureAlpha::At(const FVector2f& UV) const
{
    return Texels[Wrapped(UV.Y, Size.Y) * Size.X + Wrapped(UV.X, Size.X)] / 255.0f;
}

// Bot: Alpha is the render thread's until bDone; the rest is the render thread's alone, but for bPolling.
struct FFXTextureAlphaReader::FRead
{
    FFFXTextureAlpha Alpha;
    TUniquePtr<FRHIGPUTextureReadback> Readback;
    std::atomic<bool> bPolling = true;
    std::atomic<bool> bDone    = false;

    void Start(FRHICommandListImmediate& RHICmdList, const FTextureRHIRef& Texture)
    {
        const FIntPoint SourceSize = Texture->GetSizeXY();
        Alpha.Size = FIntPoint(FMath::Min(SourceSize.X, MaxReadSize), FMath::Min(SourceSize.Y, MaxReadSize));
        Readback = MakeUnique<FRHIGPUTextureReadback>(TEXT("FFXTextureAlpha"));

        FRDGBuilder GraphBuilder(RHICmdList);
        const FRDGTextureRef Source = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Texture, TEXT("FFXTextureAlphaSource")));
        const FRDGTextureRef Target = GraphBuilder.CreateTexture(
            FRDGTextureDesc::Create2D(Alpha.Size, PF_B8G8R8A8, FClearValueBinding::None, TexCreate_RenderTargetable | TexCreate_ShaderResource),
            TEXT("FFXTextureAlpha"));
        AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), Source, Target, FIntPoint::ZeroValue, SourceSize, FIntPoint::ZeroValue, Alpha.Size);
        AddEnqueueCopyPass(GraphBuilder, Readback.Get(), Target);
        GraphBuilder.Execute();
        bPolling = false;
    }

    // Bot: A poll asked for while the last one finished finds no readback left.
    void Poll()
    {
        if (Readback && Readback->IsReady())
        {
            int32 RowPitch = 0;
            const FColor* Pixels = static_cast<const FColor*>(Readback->Lock(RowPitch));
            Alpha.Texels.SetNumUninitialized(Alpha.Size.X * Alpha.Size.Y);
            for (int32 Y = 0; Y < Alpha.Size.Y; ++Y)
            {
                for (int32 X = 0; X < Alpha.Size.X; ++X) Alpha.Texels[Y * Alpha.Size.X + X] = Pixels[Y * RowPitch + X].A;
            }
            Readback->Unlock();
            Readback.Reset();
            bDone = true;
        }
        bPolling = false;
    }
};

const FFFXTextureAlpha* FFXTextureAlphaReader::Find(uint32 Session, int32 TextureId)
{
    const TPair<uint32, int32> Key(Session, TextureId);
    if (const TSharedPtr<FRead, ESPMode::ThreadSafe>* Known = Reads.Find(Key))
    {
        const TSharedPtr<FRead, ESPMode::ThreadSafe>& Read = *Known;
        if (Read->bDone) return &Read->Alpha;

        if (!Read->bPolling.exchange(true))
        {
            ENQUEUE_RENDER_COMMAND(FFXPollTextureAlpha)([Read](FRHICommandListImmediate&) { Read->Poll(); });
        }
        return nullptr;
    }

    const FTextureRHIRef Texture = FFXSceneTextureLibrary::OpenSharedTextureRHI(FFXSceneTextureLibrary::SharedTextureName(Session, TextureId));
    if (!Texture) return nullptr;

    const TSharedPtr<FRead, ESPMode::ThreadSafe> Read = Reads.Add(Key, MakeShared<FRead, ESPMode::ThreadSafe>());
    ENQUEUE_RENDER_COMMAND(FFXReadTextureAlpha)([Read, Texture](FRHICommandListImmediate& RHICmdList) { Read->Start(RHICmdList, Texture); });
    return nullptr;
}
