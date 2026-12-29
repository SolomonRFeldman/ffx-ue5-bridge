#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/FFXPartSurface.h"
#include "Realization/FFXRealizedLooks.h"
#include "Realization/FFXTextureAlphaReader.h"
#include "Containers/Queue.h"
#include "Subsystems/WorldSubsystem.h"
#include "glTFRuntimeParser.h"
#include "FFXRealizationSubsystem.generated.h"

class UFFXRealizedMeshFactory;
struct FFFXCharacterSource;
struct FFFXModelFile;
struct FReferenceSkeleton;
class USkeletalMesh;

// Bot: A named point of a realized model, in Bone's frame on its mesh. Rotation gives a point things are held at the standard's axes
// (FFXRealizedHold).
struct FFFXRealizedPoint
{
    FName   Name;
    FName   Bone;
    FVector Location = FVector::ZeroVector;
    FQuat   Rotation = FQuat::Identity;
};

// Bot: A realized model's FFX geometry as a mesh on its character source's skeleton, one section per segment, and
// the points its CHRDATA places: a weapon's trail (FFXPointSockets::ForWeaponPoint), and on any other model those things are held
// at. Cloth is null for a model without any.
struct FFFXRealizedMesh
{
    TObjectPtr<USkeletalMesh> Mesh;
    TArray<FFFXSegmentId> Sections;
    TArray<FFFXPartSurface> Surfaces;
    TArray<FFFXRealizedPoint> Points;
    TSharedPtr<const FFFXClothModel> Cloth;
};

// Bot: The channel ffx.realized-models: the models UE5 asks FFX for, by the names of the mod's RealizedModelMirror.cs.
USTRUCT()
struct FFFXRealizationRequests
{
    GENERATED_BODY()

    UPROPERTY() TArray<uint16> ModelIds;
};

struct FFFXRealizedModelLooks
{
    FFFXRealizedLooks Looks;

    // Bot: The FFX session whose shared textures the looks' texture ids name.
    uint32 Session = 0;

    // Bot: Bumped whenever the mod republishes the looks.
    uint32 Revision = 0;
};

// Bot: Streams the models a play world realizes from FFX: asks the mod for each while anything realizes it, and
// builds each one's mesh and reads its looks once per model, shared by every actor showing it. A mesh is prepared on a
// worker and built by UFFXRealizedMeshFactory, so the game thread only copies FFX's geometry and finishes the mesh. A
// model whose geometry won't build is reported once and waits for the mod to republish it.
UCLASS()
class UFFXRealizationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);

    // Bot: Each Realize needs its own Unrealize; the mod streams a model while any are outstanding.
    void Realize(uint16 ModelId);
    void Unrealize(uint16 ModelId);

    // Bot: Null while FFX's geometry or skeleton is on its way, while the mesh builds, and after a failure until the mod
    // republishes.
    const FFFXRealizedMesh* FindMesh(uint16 ModelId);

    // Bot: Null until the mod has published the model's looks.
    const FFFXRealizedModelLooks* FindLooks(uint16 ModelId) const;

    // Bot: Whether the part shows what is behind it over much of its area where FFX blends it, measured once from the
    // first texture FFX draws it with. Unset while that texture is on its way.
    TOptional<bool> IsSheer(uint16 ModelId, FFFXSegmentId Part);

private:
    struct FRealizedModel
    {
        int32 Users = 0;
        TOptional<FFFXRealizedMesh> Mesh;
        // Bot: Nonzero while a build runs; a build that finishes under another ticket is stale.
        uint32 BuildTicket = 0;
        bool bGeometryRejected = false;
        TOptional<FFFXRealizedModelLooks> Looks;
        bool bLooksStale = true;
        TMap<FFFXSegmentId, bool> SheerParts;
    };

    // Bot: A worker's output for one build: the LOD for the factory, the rest of the mesh, or why it failed.
    struct FPrepared
    {
        uint16 ModelId = 0;
        uint32 Ticket = 0;
        FglTFRuntimeMeshLOD LOD;
        FFFXRealizedMesh Mesh;
        FString Error;
    };
    using FPreparedQueue = TQueue<FPrepared, EQueueMode::Mpsc>;

    static FPrepared Prepare(uint16 ModelId, uint32 Ticket, const TArray<uint8>& Payload, const FFFXCharacterSource& Source,
                             const FReferenceSkeleton& SourceSkeleton);

    // Bot: The mod sent, replaced or withdrew a model's geometry or looks.
    void ForgetGeometry(const FString& ModelKey);
    void MarkLooksStale(const FString& ModelKey);

    void StartBuild(uint16 ModelId, FRealizedModel& Realized);
    void BuildPrepared();
    void Finish(uint16 ModelId, uint32 Ticket, USkeletalMesh* Mesh, FFFXRealizedMesh Built);
    FRealizedModel* FindBuilding(uint16 ModelId, uint32 Ticket);
    void ReadLooks(uint16 ModelId, FRealizedModel& Realized);
    void PublishRequests();
    void Fail(const FString& Reason);

    TFFXStateSender<FFFXRealizationRequests> Requests;
    TFFXStoreReceiver<FFFXModelFile> Geometry;
    TFFXStoreReceiver<FFFXSentLooks> SentLooks;
    FFXTextureAlphaReader TextureAlphas;

    TMap<uint16, FRealizedModel> Models;
    TObjectPtr<UFFXRealizedMeshFactory> Factory;
    TSharedRef<FPreparedQueue, ESPMode::ThreadSafe> Prepared = MakeShared<FPreparedQueue, ESPMode::ThreadSafe>();
    uint32 LastTicket = 0;
    TSet<FString> ReportedFailures;
};
