#include "FFXMaterialSlotLibrary.h"

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "Engine/Blueprint.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Materials/MaterialInterface.h"
#include "Realization/FFXRealizedMeshComponent.h"
#include "StandIns/FFXStandInSummary.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMaterialSlotLibrary)

namespace
{
    // Bot: Null for a component placed in a level.
    UBlueprint* BlueprintOf(const UActorComponent& Component)
    {
        const UClass* Class = Component.GetTypedOuter<UClass>();
        return Class ? UBlueprint::GetBlueprintFromClass(Class) : nullptr;
    }

    const UClass* ActorClassOf(const UActorComponent& Component)
    {
        if (const UBlueprint* Blueprint = BlueprintOf(Component)) return Blueprint->GeneratedClass;
        return Component.GetOwner() ? Component.GetOwner()->GetClass() : nullptr;
    }

    bool ReadParts(const FString& Model, TArray<FFFXSegmentId>& OutParts, FString& Problem)
    {
        const FString File = FFXExtractPaths::Skeleton(Model);
        if (!IFileManager::Get().FileExists(*File))
        {
            Problem = FString::Printf(TEXT("%s isn't in the dump; run Dump FFX, or check the name"), *Model);
            return false;
        }

        FFFXModelSkeleton Skeleton;
        TArray<FFFXMeshSegment> Segments;
        if (!FFFXSkeletonFile::ReadModel(File, Skeleton, Segments, Problem)) return false;

        for (const FFFXMeshSegment& Segment : Segments) OutParts.Add(Segment.Id);
        return true;
    }
}

TArray<FString> UFFXMaterialSlotLibrary::PullSlots(UFFXRealizedMeshComponent* Component)
{
    if (!Component) return { TEXT("no FFX Realized Mesh to pull slots for") };

    const UClass* ActorClass = ActorClassOf(*Component);
    const TOptional<FFXStandInSummary> StandIn = ActorClass ? FFXStandInSummary::Of(*ActorClass) : TOptional<FFXStandInSummary>();
    if (!StandIn || StandIn->Claims.Models.IsEmpty()) return { TEXT("its FFX Stand-In lists no Models, so there are no slots to pull") };

    TArray<FString> Problems;
    TArray<FFFXMaterialSlot> Unlisted = Component->Slots;
    TArray<FFFXMaterialSlot> Pulled;
    for (const FString& Model : StandIn->Claims.Models)
    {
        TArray<FFFXSegmentId> Parts;
        FString Problem;
        if (!ReadParts(Model, Parts, Problem)) Problems.Add(Problem);

        for (const FFFXSegmentId& Part : Parts)
        {
            FFFXMaterialSlot& Slot = Pulled.AddDefaulted_GetRef();
            Slot.Model = Model;
            Slot.Mesh  = Part.Mesh;
            Slot.Part  = Part.Segment;

            const int32 Known = Unlisted.IndexOfByPredicate([&Slot](const FFFXMaterialSlot& Each)
            {
                return Each.Model == Slot.Model && Each.Mesh == Slot.Mesh && Each.Part == Slot.Part;
            });
            if (Known == INDEX_NONE) continue;
            Slot.Material = Unlisted[Known].Material;
            Unlisted.RemoveAt(Known);
        }
    }
    for (const FFFXMaterialSlot& Slot : Unlisted)
    {
        if (Slot.Material) Pulled.Add(Slot);
    }

    Component->Modify();
    Component->Slots = MoveTemp(Pulled);
    if (UBlueprint* Blueprint = BlueprintOf(*Component)) FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
    return Problems;
}
