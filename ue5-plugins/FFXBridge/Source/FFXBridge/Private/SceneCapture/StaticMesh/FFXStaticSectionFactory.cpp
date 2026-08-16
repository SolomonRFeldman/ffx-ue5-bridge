#include "SceneCapture/StaticMesh/FFXStaticSectionFactory.h"

#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshDescription.h"

namespace
{
    // Bot: Each slot gets its own polygon group, which becomes a material slot.
    bool AppendSlot(FMeshDescription& Description, const FFXStaticSectionFactory::FSlot& Slot, FName SlotName)
    {
        if (Slot.Positions.Num() < 3 || Slot.Indices.Num() < 3) return false;

        FStaticMeshAttributes Attributes(Description);

        TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
        TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
        TVertexInstanceAttributesRef<FVector2f> Uvs = Attributes.GetVertexInstanceUVs();
        TVertexInstanceAttributesRef<FVector4f> Colours = Attributes.GetVertexInstanceColors();

        TArray<FVertexID> VertexIds;
        VertexIds.Reserve(Slot.Positions.Num());
        for (int32 v = 0; v < Slot.Positions.Num(); ++v)
        {
            const FVertexID Id = Description.CreateVertex();
            Positions[Id] = FVector3f(Slot.Positions[v]);
            VertexIds.Add(Id);
        }

        const FPolygonGroupID PolygonGroup = Description.CreatePolygonGroup();

        // Bot: The build matches a section to its material by slot name; unnamed groups all resolve
        // to the first slot.
        Attributes.GetPolygonGroupMaterialSlotNames()[PolygonGroup] = SlotName;

        int32 Triangles = 0;

        for (int32 i = 0; i + 2 < Slot.Indices.Num(); i += 3)
        {
            FVertexInstanceID Corners[3];
            bool bUsable = true;

            for (int32 c = 0; c < 3; ++c)
            {
                const int32 Index = Slot.Indices[i + c];
                if (!VertexIds.IsValidIndex(Index)) { bUsable = false; break; }

                const FVertexInstanceID Instance = Description.CreateVertexInstance(VertexIds[Index]);

                Normals[Instance] = Slot.Normals.IsValidIndex(Index)
                    ? FVector3f(Slot.Normals[Index])
                    : FVector3f::ZAxisVector;

                Uvs.Set(Instance, 0, Slot.Uvs.IsValidIndex(Index)
                    ? FVector2f(Slot.Uvs[Index])
                    : FVector2f::ZeroVector);

                const FLinearColor Colour = Slot.Colours.IsValidIndex(Index)
                    ? Slot.Colours[Index]
                    : FLinearColor::White;
                Colours[Instance] = FVector4f(Colour.R, Colour.G, Colour.B, Colour.A);

                Corners[c] = Instance;
            }

            if (!bUsable) continue;

            Description.CreateTriangle(PolygonGroup, Corners);
            ++Triangles;
        }

        return Triangles > 0;
    }
}

UStaticMeshComponent* FFXStaticSectionFactory::Create(
    USceneComponent* Parent, TConstArrayView<FSlot> Slots, FName Name)
{
    if (Parent == nullptr || Slots.Num() == 0) return nullptr;

    FMeshDescription Description;
    FStaticMeshAttributes(Description).Register();

    TArray<FStaticMaterial> SlotMaterials;
    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
        const FName SlotName(*FString::Printf(TEXT("FFXSlot%d"), Index));

        if (AppendSlot(Description, Slots[Index], SlotName))
        {
            SlotMaterials.Add(FStaticMaterial(Slots[Index].Material, SlotName));
        }
    }

    if (Description.Triangles().Num() == 0) return nullptr;

    UStaticMesh* Mesh = NewObject<UStaticMesh>(Parent, Name);
    Mesh->NeverStream = true;

    // Bot: Slots must exist before the build, or the polygon groups have nothing to bind to.
    for (const FStaticMaterial& Material : SlotMaterials)
    {
        Mesh->GetStaticMaterials().Add(Material);
    }

    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bBuildSimpleCollision  = false;
    Params.bFastBuild             = true;   // Bot: source is already triangulated; skips the editor build
    Params.bAllowCpuAccess        = false;
    Params.bCommitMeshDescription = false;

    // Bot: FFX packs cutouts into atlases, where half-precision UVs land on the wrong side of an
    // alpha edge.
    UStaticMesh::FBuildMeshDescriptionsLODParams& LodParams = Params.PerLODOverrides.AddDefaulted_GetRef();
    LodParams.bUseFullPrecisionUVs = true;

    Mesh->BuildFromMeshDescriptions({ &Description }, Params);

    // Bot: bAllowCpuAccess false leaves nothing to cook collision from, so the body setup must stop
    // claiming it has triangle data to give.
    if (UBodySetup* BodySetup = Mesh->GetBodySetup())
    {
        BodySetup->CollisionTraceFlag           = CTF_UseSimpleAsComplex;
        BodySetup->bNeverNeedsCookedCollisionData = true;
    }

    UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Parent->GetOwner());
    Component->SetupAttachment(Parent);
    Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->RegisterComponent();
    Component->SetStaticMesh(Mesh);

    const UPrimitiveComponent* ParentPrimitive = Cast<UPrimitiveComponent>(Parent);
    Component->SetCastShadow(ParentPrimitive ? ParentPrimitive->CastShadow : true);

    return Component;
}
