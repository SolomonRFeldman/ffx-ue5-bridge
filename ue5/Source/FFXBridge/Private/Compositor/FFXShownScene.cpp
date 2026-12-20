#include "Compositor/FFXShownScene.h"

#include "Engine/Texture.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "TextureResource.h"

void FFXShownScene::Follow(TConstArrayView<UTexture*> Textures)
{
    check(Textures.Num() == Count);

    for (int32 Index = 0; Index < Count; ++Index)
    {
        FTextureReference* Reference = &Textures[Index]->TextureReference;
        ENQUEUE_RENDER_COMMAND(FFXFollowSceneTexture)([this, Index, Reference](FRHICommandListImmediate&)
        {
            References[Index] = Reference->TextureReferenceRHI;
        });
    }
    FlushRenderingCommands();
}

void FFXShownScene::Show_RenderThread(FRHICommandListBase& RHICmdList, const FFXMirroredScene& Scene)
{
    bShowsOpaque = Scene.HasOpaque();
    bShowsTransparent = Scene.HasTransparent();

    for (int32 Index = 0; Index < Count; ++Index)
    {
        FRHITexture* Texture = Scene.Textures[Index];
        if (!Texture || Texture == Pointed[Index].GetReference()) continue;

        RHICmdList.UpdateTextureReference(References[Index], Texture);
        Pointed[Index] = Texture;
    }
}
