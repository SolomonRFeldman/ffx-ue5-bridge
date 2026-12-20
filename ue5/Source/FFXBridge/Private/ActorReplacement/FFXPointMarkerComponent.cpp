#include "ActorReplacement/FFXPointMarkerComponent.h"

#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "SceneManagement.h"
#include "SceneView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPointMarkerComponent)

namespace
{
    constexpr float AxisLength = 6.0f;

    class FFFXPointMarkerProxy final : public FPrimitiveSceneProxy
    {
    public:
        explicit FFFXPointMarkerProxy(const UPrimitiveComponent* Component) : FPrimitiveSceneProxy(Component) {}

        virtual SIZE_T GetTypeHash() const override
        {
            static size_t UniquePointer;
            return reinterpret_cast<size_t>(&UniquePointer);
        }

        virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap,
                                            FMeshElementCollector& Collector) const override
        {
            const FMatrix& Placement = GetLocalToWorld();
            const FVector Origin = Placement.GetOrigin();
            for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ++ViewIndex)
            {
                if (!(VisibilityMap & (1 << ViewIndex))) continue;
                FPrimitiveDrawInterface* Draw = Collector.GetPDI(ViewIndex);
                Draw->DrawLine(Origin, Origin + Placement.GetUnitAxis(EAxis::X) * AxisLength, FLinearColor::Red, SDPG_Foreground);
                Draw->DrawLine(Origin, Origin + Placement.GetUnitAxis(EAxis::Y) * AxisLength, FLinearColor::Green, SDPG_Foreground);
                Draw->DrawLine(Origin, Origin + Placement.GetUnitAxis(EAxis::Z) * AxisLength, FLinearColor::Blue, SDPG_Foreground);
                Draw->DrawPoint(Origin, FLinearColor(1.0f, 0.5f, 0.0f), 6.0f, SDPG_Foreground);
            }
        }

        virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
        {
            FPrimitiveViewRelevance Relevance;
            Relevance.bDrawRelevance = IsShown(View);
            Relevance.bDynamicRelevance = true;
            Relevance.bEditorPrimitiveRelevance = UseEditorCompositing(View);
            return Relevance;
        }

        virtual uint32 GetMemoryFootprint() const override { return sizeof(*this) + GetAllocatedSize(); }
    };
}

UFFXPointMarkerComponent::UFFXPointMarkerComponent()
{
    bHiddenInGame = true;
    bIsEditorOnly = true;
    CastShadow = false;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
}

FPrimitiveSceneProxy* UFFXPointMarkerComponent::CreateSceneProxy()
{
    return new FFFXPointMarkerProxy(this);
}

FBoxSphereBounds UFFXPointMarkerComponent::CalcBounds(const FTransform& LocalToWorld) const
{
    return FBoxSphereBounds(LocalToWorld.GetLocation(), FVector(AxisLength), AxisLength);
}
