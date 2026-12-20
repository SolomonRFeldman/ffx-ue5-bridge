#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;

// Bot: Places a screen-covering quad just past the player camera's near plane, facing it, for layers that carry FFX's
// mirrored scene as geometry. Their pixels sit at FFX's depths, so the quad's own bounds never cull them.
namespace FFXCameraLockedQuad
{
    void FaceCamera(UStaticMeshComponent& Quad);

    FBoxSphereBounds UnboundedBounds(const FTransform& LocalToWorld);
}
