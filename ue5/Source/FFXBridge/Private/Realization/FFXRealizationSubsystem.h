#pragma once

#include "CoreMinimal.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/FFXRealizationRequestChannel.h"
#include "Realization/FFXRealizedLooks.h"
#include "Realization/FFXRealizedModelMirror.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXRealizationSubsystem.generated.h"

class USkeletalMesh;

// Bot: A named point of a realized model: Location in Bone's frame, on its mesh.
struct FFFXRealizedPoint
{
    FName   Name;
    FName   Bone;
    FVector Location = FVector::ZeroVector;
};

// Bot: A realized model's FFX geometry as a mesh on its character source's skeleton, one section per segment, and, for
// a weapon, the points its CHRDATA places that have a weapon point name (FFXPointSockets::ForWeaponPoint). Cloth is
// null for a model without any.
struct FFFXRealizedMesh
{
    TObjectPtr<USkeletalMesh> Mesh;
    TArray<FFFXSegmentId> Sections;
    TArray<FFFXRealizedPoint> Points;
    TSharedPtr<const FFFXClothModel> Cloth;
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
// builds each one's mesh and reads its looks once per model, shared by every actor showing it. A model whose
// geometry won't build is reported once and waits for the mod to republish it.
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

    // Bot: Null while FFX's geometry or skeleton is on its way, and after a failure until the mod republishes.
    const FFFXRealizedMesh* FindMesh(uint16 ModelId);

    // Bot: Null until the mod has published the model's looks.
    const FFFXRealizedModelLooks* FindLooks(uint16 ModelId) const;

private:
    struct FRealizedModel
    {
        int32 Users = 0;
        TOptional<FFFXRealizedMesh> Mesh;
        bool bGeometryRejected = false;
        TOptional<FFFXRealizedModelLooks> Looks;
        bool bLooksStale = true;
    };

    void TryBuild(uint16 ModelId, FRealizedModel& Realized);
    void ReadLooks(uint16 ModelId, FRealizedModel& Realized);
    void PublishRequests();
    void Fail(const FString& Reason);

    FFXRealizedModelMirror Mirror;
    FFXRealizationRequestChannel Requests;
    bool bMirrorOpen = false;

    TMap<uint16, FRealizedModel> Models;
    TSet<FString> ReportedFailures;
};
