#include "Realization/FFXRealizationSubsystem.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"
#include "CharacterAnimation/Transport/FFXModelFile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/Parse.h"
#include "Realization/FFXRealizedHold.h"
#include "Realization/FFXRealizedMeshBuilder.h"
#include "Realization/FFXRealizedMeshFactory.h"
#include "Tasks/Task.h"

namespace
{
    // Bot: Valefor, whose blended parts look solid, has at most 9% of any part sheer; the parts of Shiva that look
    // see-through, her lace, hair tips and skirt, have at least 50%, and the ice of her entrance 30%.
    constexpr float SheerPartShare = 0.25f;

    // Bot: As the mod's RealizedModelMirror.cs keys its stores.
    FString KeyOf(uint16 ModelId) { return FString::Printf(TEXT("%04X"), ModelId); }
    uint16 ModelOf(const FString& Key) { return static_cast<uint16>(FParse::HexNumber(*Key)); }

    // Bot: None for a point nothing asks a realized model for. Other kinds use the weapon points' numbers for points of their own.
    FName NameOfPoint(uint16 ModelId, EFFXModelPoint Point)
    {
        if (FFXModelPath::KindOf(ModelId) == FFXModelPath::WeaponKind) return FFXPointSockets::ForWeaponPoint(Point);

        switch (Point)
        {
            case EFFXModelPoint::LeftHand:
            case EFFXModelPoint::RightHand:
            case EFFXModelPoint::WeaponHand:
            case EFFXModelPoint::Armor:
                return FFXPointSockets::ForPoint(Point);
            default:
                return NAME_None;
        }
    }

    FQuat TurnOfPoint(uint16 ModelId, EFFXModelPoint Point)
    {
        return FFXModelPath::KindOf(ModelId) == FFXModelPath::WeaponKind ? FQuat::Identity : FFXRealizedHold::StandardOnJoint(Point, ModelId).GetRotation();
    }
}

bool UFFXRealizationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXRealizationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Requests = Channels.SendState<FFFXRealizationRequests>(TEXT("ffx.realized-models"));
    Geometry = Channels.ReceiveStore<FFFXModelFile>(TEXT("ffx.realized-geometry"));
    Geometry.Changed(this, [this](const FString& ModelKey) { ForgetGeometry(ModelKey); });
    SentLooks = Channels.ReceiveStore<FFFXSentLooks>(TEXT("ffx.realized-looks"));
    SentLooks.Changed(this, [this](const FString& ModelKey) { MarkLooksStale(ModelKey); });

    Factory = NewObject<UFFXRealizedMeshFactory>(this);
    if (!Factory->Start(this)) Fail(TEXT("glTFRuntime couldn't start a parser"));
}

void UFFXRealizationSubsystem::Deinitialize()
{
    Models.Reset();
    Super::Deinitialize();
}

TStatId UFFXRealizationSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXRealizationSubsystem, STATGROUP_Tickables);
}

void UFFXRealizationSubsystem::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
    Super::AddReferencedObjects(InThis, Collector);

    UFFXRealizationSubsystem* This = CastChecked<UFFXRealizationSubsystem>(InThis);
    Collector.AddReferencedObject(This->Factory);
    for (TPair<uint16, FRealizedModel>& Realized : This->Models)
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
    if (Models.IsEmpty()) TextureAlphas.Forget();
    PublishRequests();
}

void UFFXRealizationSubsystem::Tick(float DeltaTime)
{
    BuildPrepared();

    for (TPair<uint16, FRealizedModel>& Realized : Models)
    {
        if (Realized.Value.bLooksStale) ReadLooks(Realized.Key, Realized.Value);
    }
}

void UFFXRealizationSubsystem::ForgetGeometry(const FString& ModelKey)
{
    FRealizedModel* Realized = Models.Find(ModelOf(ModelKey));
    if (!Realized) return;

    Realized->Mesh.Reset();
    Realized->BuildTicket = 0;
    Realized->bGeometryRejected = false;
    Realized->SheerParts.Reset();
}

void UFFXRealizationSubsystem::MarkLooksStale(const FString& ModelKey)
{
    if (FRealizedModel* Realized = Models.Find(ModelOf(ModelKey))) Realized->bLooksStale = true;
}

const FFFXRealizedMesh* UFFXRealizationSubsystem::FindMesh(uint16 ModelId)
{
    FRealizedModel* Realized = Models.Find(ModelId);
    if (!ensureMsgf(Realized, TEXT("%s's mesh asked for while it isn't realized"), *FFXModelPath::Describe(ModelId))) return nullptr;

    if (!Realized->Mesh && !Realized->BuildTicket && !Realized->bGeometryRejected) StartBuild(ModelId, *Realized);
    return Realized->Mesh.GetPtrOrNull();
}

const FFFXRealizedModelLooks* UFFXRealizationSubsystem::FindLooks(uint16 ModelId) const
{
    const FRealizedModel* Realized = Models.Find(ModelId);
    return Realized ? Realized->Looks.GetPtrOrNull() : nullptr;
}

TOptional<bool> UFFXRealizationSubsystem::IsSheer(uint16 ModelId, FFFXSegmentId Part)
{
    FRealizedModel* Realized = Models.Find(ModelId);
    if (!Realized || !Realized->Mesh || !Realized->Looks) return NullOpt;
    if (const bool* Known = Realized->SheerParts.Find(Part)) return *Known;

    const FFFXRealizedSegmentLook* Look = Realized->Looks->Looks.Find(Part);
    const int32 Section = Realized->Mesh->Sections.IndexOfByKey(Part);
    if (!Look || Section == INDEX_NONE) return NullOpt;

    float Share = 0.0f;
    if (Look->Paint.TextureId != INDEX_NONE)
    {
        const FFFXTextureAlpha* Alpha = TextureAlphas.Find(Realized->Looks->Session, Look->Paint.TextureId);
        if (!Alpha) return NullOpt;
        Share = Realized->Mesh->Surfaces[Section].SheerShare(*Alpha, Look->Paint.AlphaThreshold);
    }

    UE_LOG(LogTemp, Log, TEXT("[realized] %s mesh %d part %d: %.0f%% sheer"), *FFXModelPath::Describe(ModelId), Part.Mesh, Part.Segment, Share * 100.0f);
    return Realized->SheerParts.Add(Part, Share > SheerPartShare);
}

void UFFXRealizationSubsystem::StartBuild(uint16 ModelId, FRealizedModel& Realized)
{
    FFFXModelFile File;
    if (!Geometry.TryGet(KeyOf(ModelId), File)) return;

    // Bot: The skeleton mirror publishes a model as soon as an actor of it is enabled, well before the mod reads the
    // geometry back; until then UFFXActorPoses has nothing and reports why.
    TSharedPtr<const FFFXCharacterSource> Source = GetWorld()->GetSubsystem<UFFXActorPoses>()->GetCharacterSource(ModelId, *GetDefault<UFFXVanillaSkeletonProfile>());
    if (!Source) return;

    const uint32 Ticket = Realized.BuildTicket = ++LastTicket;
    FReferenceSkeleton SourceSkeleton = Source->SourceMesh->GetRefSkeleton();
    UE::Tasks::Launch(UE_SOURCE_LOCATION,
        [Queue = Prepared, ModelId, Ticket, Payload = MoveTemp(File.Bytes), Source = MoveTemp(Source), SourceSkeleton = MoveTemp(SourceSkeleton)]
        {
            Queue->Enqueue(Prepare(ModelId, Ticket, Payload, *Source, SourceSkeleton));
        });
}

UFFXRealizationSubsystem::FPrepared UFFXRealizationSubsystem::Prepare(uint16 ModelId, uint32 Ticket, const TArray<uint8>& Payload,
                                                                      const FFFXCharacterSource& Source, const FReferenceSkeleton& SourceSkeleton)
{
    FPrepared Out;
    Out.ModelId = ModelId;
    Out.Ticket = Ticket;

    const FString Model = FFXModelPath::Describe(ModelId);
    FFFXModelSkeleton Skeleton;
    TArray<FFFXMeshSegment> Segments;
    FFFXClothModel Cloth;
    if (!FFFXSkeletonFile::ParseModel(Payload, Model, Skeleton, Segments, Out.Error)
        || !FFXRealizedMeshBuilder::Prepare(Segments, Skeleton, Source, SourceSkeleton, Out.LOD, Cloth, Out.Error))
    {
        Out.Error = FString::Printf(TEXT("can't realize %s: %s"), *Model, *Out.Error);
        return Out;
    }

    if (!Cloth.IsEmpty()) Out.Mesh.Cloth = MakeShared<const FFFXClothModel>(MoveTemp(Cloth));
    for (const FFFXMeshSegment& Segment : Segments)
    {
        Out.Mesh.Sections.Add(Segment.Id);
        Out.Mesh.Surfaces.Add(FFFXPartSurface::Of(Segment));
    }

    // Bot: The mesh's bones rest at the joints' bind poses (UFFXVanillaSkeletonProfile).
    const TArray<FMatrix> BindWorld = FFFXSkeletonFile::BindWorldPoses(Skeleton.Joints);
    for (const FFFXSkeletonPoint& Point : Skeleton.Points)
    {
        const FName Name = NameOfPoint(ModelId, Point.Point);
        if (Name.IsNone()) continue;

        const FMatrix& Joint = BindWorld[Point.Joint];
        const FVector OnMesh = FFXModelBasis::PointMatrix().TransformPosition(Joint.TransformPosition(Point.Offset));
        Out.Mesh.Points.Add({ Name, FName(Skeleton.Joints[Point.Joint].Name), FFXModelBasis::ToUnreal(Joint).InverseTransformPosition(OnMesh),
                                TurnOfPoint(ModelId, Point.Point) });
    }
    return Out;
}

void UFFXRealizationSubsystem::BuildPrepared()
{
    FPrepared Ready;
    while (Prepared->Dequeue(Ready))
    {
        FRealizedModel* Realized = FindBuilding(Ready.ModelId, Ready.Ticket);
        if (!Realized) continue;

        if (!Ready.Error.IsEmpty())
        {
            Fail(Ready.Error);
            Realized->BuildTicket = 0;
            Realized->bGeometryRejected = true;
            continue;
        }

        Factory->Build(MoveTemp(Ready.LOD),
            [Self = TWeakObjectPtr<UFFXRealizationSubsystem>(this), ModelId = Ready.ModelId, Ticket = Ready.Ticket, Built = MoveTemp(Ready.Mesh)](USkeletalMesh* Mesh) mutable
            {
                if (Self.IsValid()) Self->Finish(ModelId, Ticket, Mesh, MoveTemp(Built));
            });
    }
}

void UFFXRealizationSubsystem::Finish(uint16 ModelId, uint32 Ticket, USkeletalMesh* Mesh, FFFXRealizedMesh Built)
{
    FRealizedModel* Realized = FindBuilding(ModelId, Ticket);
    if (!Realized) return;
    Realized->BuildTicket = 0;

    if (!Mesh)
    {
        Fail(FString::Printf(TEXT("can't realize %s: glTFRuntime couldn't build the mesh (its errors are in the log)"), *FFXModelPath::Describe(ModelId)));
        Realized->bGeometryRejected = true;
        return;
    }

    Built.Mesh = Mesh;
    Realized->Mesh = MoveTemp(Built);
}

UFFXRealizationSubsystem::FRealizedModel* UFFXRealizationSubsystem::FindBuilding(uint16 ModelId, uint32 Ticket)
{
    FRealizedModel* Realized = Models.Find(ModelId);
    return Realized && Realized->BuildTicket == Ticket ? Realized : nullptr;
}

void UFFXRealizationSubsystem::ReadLooks(uint16 ModelId, FRealizedModel& Realized)
{
    FFFXSentLooks Sent;
    if (!SentLooks.TryGet(KeyOf(ModelId), Sent)) return;
    Realized.bLooksStale = false;

    FFFXRealizedLooks Looks;
    for (FFFXRealizedSegmentLook& Look : Sent.Segments) Looks.Add({ Look.Mesh, Look.Segment }, MoveTemp(Look));

    const uint32 Revision = Realized.Looks ? Realized.Looks->Revision + 1 : 1;
    Realized.Looks = FFFXRealizedModelLooks{ MoveTemp(Looks), Sent.Session, Revision };
}

void UFFXRealizationSubsystem::PublishRequests()
{
    TArray<uint16> ModelIds;
    Models.GetKeys(ModelIds);
    Requests.Set({ MoveTemp(ModelIds) });
}

void UFFXRealizationSubsystem::Fail(const FString& Reason)
{
    if (ReportedFailures.Contains(Reason)) return;
    ReportedFailures.Add(Reason);
    UE_LOG(LogTemp, Error, TEXT("[realized] %s"), *Reason);
}
