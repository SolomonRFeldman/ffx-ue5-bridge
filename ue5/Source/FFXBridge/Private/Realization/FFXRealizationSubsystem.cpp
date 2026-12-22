#include "Realization/FFXRealizationSubsystem.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Realization/FFXRealizedMeshBuilder.h"

bool UFFXRealizationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXRealizationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    PublishRequests();
}

void UFFXRealizationSubsystem::Deinitialize()
{
    Models.Reset();
    PublishRequests();
    Super::Deinitialize();
}

TStatId UFFXRealizationSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXRealizationSubsystem, STATGROUP_Tickables);
}

void UFFXRealizationSubsystem::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
    Super::AddReferencedObjects(InThis, Collector);

    for (TPair<uint16, FRealizedModel>& Realized : CastChecked<UFFXRealizationSubsystem>(InThis)->Models)
    {
        if (Realized.Value.Mesh) Collector.AddReferencedObject(Realized.Value.Mesh->Mesh);
    }
}

void UFFXRealizationSubsystem::Realize(uint16 ModelId)
{
    if (Models.FindOrAdd(ModelId).Users++ == 0) PublishRequests();
}

void UFFXRealizationSubsystem::Unrealize(uint16 ModelId)
{
    FRealizedModel* Realized = Models.Find(ModelId);
    if (!ensureMsgf(Realized, TEXT("%s unrealized more often than realized"), *FFXModelPath::Describe(ModelId))) return;
    if (--Realized->Users > 0) return;

    Models.Remove(ModelId);
    PublishRequests();
}

void UFFXRealizationSubsystem::Tick(float DeltaTime)
{
    if (!bMirrorOpen) bMirrorOpen = Mirror.Open();
    if (!bMirrorOpen || Models.IsEmpty()) return;

    const FFXRealizedModelMirror::FChanges Changes = Mirror.TakeChanges();
    for (TPair<uint16, FRealizedModel>& Realized : Models)
    {
        if (Changes.Geometry.Contains(Realized.Key))
        {
            Realized.Value.Mesh.Reset();
            Realized.Value.bGeometryRejected = false;
        }
        if (Changes.Looks.Contains(Realized.Key)) Realized.Value.bLooksStale = true;
        if (Realized.Value.bLooksStale) ReadLooks(Realized.Key, Realized.Value);
    }
}

const FFFXRealizedMesh* UFFXRealizationSubsystem::FindMesh(uint16 ModelId)
{
    FRealizedModel* Realized = Models.Find(ModelId);
    if (!ensureMsgf(Realized, TEXT("%s's mesh asked for while it isn't realized"), *FFXModelPath::Describe(ModelId))) return nullptr;

    if (!Realized->Mesh && !Realized->bGeometryRejected && bMirrorOpen) TryBuild(ModelId, *Realized);
    return Realized->Mesh.GetPtrOrNull();
}

const FFFXRealizedModelLooks* UFFXRealizationSubsystem::FindLooks(uint16 ModelId) const
{
    const FRealizedModel* Realized = Models.Find(ModelId);
    return Realized ? Realized->Looks.GetPtrOrNull() : nullptr;
}

void UFFXRealizationSubsystem::TryBuild(uint16 ModelId, FRealizedModel& Realized)
{
    TArray<uint8> Payload;
    if (!Mirror.CopyGeometry(ModelId, Payload)) return;

    // Bot: The skeleton mirror publishes a model as soon as an actor of it is enabled, well before the mod reads the
    // geometry back; until then the hub has nothing and reports why.
    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    const TSharedPtr<const FFFXCharacterSource> Source = Hub->GetCharacterSource(ModelId, *GetDefault<UFFXVanillaSkeletonProfile>());
    if (!Source) return;

    const FString Model = FFXModelPath::Describe(ModelId);
    FFFXModelSkeleton Skeleton;
    TArray<FFFXMeshSegment> Segments;
    FString Error;
    USkeletalMesh* Mesh = nullptr;
    FFFXClothModel Cloth;
    if (FFFXSkeletonFile::ParseModel(Payload, Model, Skeleton, Segments, Error))
    {
        Mesh = FFXRealizedMeshBuilder::Build(Segments, Skeleton.Joints, *Source, this, Cloth, Error);
    }

    if (!Mesh)
    {
        Fail(FString::Printf(TEXT("can't realize %s: %s"), *Model, *Error));
        Realized.bGeometryRejected = true;
        return;
    }

    FFFXRealizedMesh& Built = Realized.Mesh.Emplace();
    Built.Mesh = Mesh;
    if (!Cloth.IsEmpty()) Built.Cloth = MakeShared<const FFFXClothModel>(MoveTemp(Cloth));
    for (const FFFXMeshSegment& Segment : Segments) Built.Sections.Add(Segment.Id);

    // Bot: Other kinds of model use the weapon points' numbers for points of their own.
    if (FFXModelPath::KindOf(ModelId) != FFXModelPath::WeaponKind) return;

    // Bot: The mesh's bones rest at the joints' bind poses (UFFXVanillaSkeletonProfile).
    const TArray<FMatrix> BindWorld = FFFXSkeletonFile::BindWorldPoses(Skeleton.Joints);
    for (const FFFXSkeletonPoint& Point : Skeleton.Points)
    {
        const FName Name = FFXPointSockets::ForWeaponPoint(Point.Point);
        if (Name.IsNone()) continue;

        const FMatrix& Joint = BindWorld[Point.Joint];
        const FVector OnMesh = FFXModelBasis::PointMatrix().TransformPosition(Joint.TransformPosition(Point.Offset));
        Built.Points.Add({ Name, FName(Skeleton.Joints[Point.Joint].Name), FFXModelBasis::ToUnreal(Joint).InverseTransformPosition(OnMesh) });
    }
}

void UFFXRealizationSubsystem::ReadLooks(uint16 ModelId, FRealizedModel& Realized)
{
    TArray<uint8> Payload;
    if (!Mirror.CopyLooks(ModelId, Payload)) return;
    Realized.bLooksStale = false;

    FFFXRealizedLooks Looks;
    uint32 Session = 0;
    FString Error;
    if (!FFXRealizedLookPayload::Parse(Payload, Session, Looks, Error))
    {
        Fail(FString::Printf(TEXT("%s's looks don't parse: %s"), *FFXModelPath::Describe(ModelId), *Error));
        return;
    }

    const uint32 Revision = Realized.Looks ? Realized.Looks->Revision + 1 : 1;
    Realized.Looks = FFFXRealizedModelLooks{ MoveTemp(Looks), Session, Revision };
}

void UFFXRealizationSubsystem::PublishRequests()
{
    TArray<uint16> ModelIds;
    Models.GetKeys(ModelIds);
    Requests.Publish(ModelIds);
}

void UFFXRealizationSubsystem::Fail(const FString& Reason)
{
    if (ReportedFailures.Contains(Reason)) return;
    ReportedFailures.Add(Reason);
    UE_LOG(LogTemp, Error, TEXT("[realized] %s"), *Reason);
}
