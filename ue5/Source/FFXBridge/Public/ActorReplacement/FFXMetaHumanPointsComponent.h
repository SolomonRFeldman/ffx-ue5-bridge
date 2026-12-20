#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Effects/FFXModelPoint.h"
#include "FFXMetaHumanPointsComponent.generated.h"

class USceneComponent;
class USkeletalMesh;
class USkeletalMeshComponent;

UENUM()
enum class EFFXMetaHumanMesh : uint8
{
    Body,
    Face,
};

// Bot: Where a point sits on its bone, before its offset.
UENUM()
enum class EFFXMetaHumanPointFit : uint8
{
    OnBone       UMETA(DisplayName = "On The Bone"),
    TopOfMesh    UMETA(DisplayName = "Top Of The Mesh", ToolTip = "Straight above the bone, at the top of the mesh's reference pose."),
    BottomOfMesh UMETA(DisplayName = "Bottom Of The Mesh", ToolTip = "Straight below the bone, at the bottom of the mesh's reference pose: the sole under a foot."),
};

USTRUCT()
struct FFFXMetaHumanPoint
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, Category="FFX")
    EFFXModelPoint Point = EFFXModelPoint::Root;

    // Bot: Off, the point isn't given, for a stand-in that authors it itself.
    UPROPERTY(EditAnywhere, Category="FFX", meta=(InlineEditConditionToggle))
    bool bGive = true;

    UPROPERTY(EditAnywhere, Category="FFX")
    EFFXMetaHumanMesh Mesh = EFFXMetaHumanMesh::Body;

    UPROPERTY(EditAnywhere, Category="FFX", meta=(EditCondition="bGive"))
    FName Bone;

    UPROPERTY(EditAnywhere, Category="FFX")
    EFFXMetaHumanPointFit Fit = EFFXMetaHumanPointFit::OnBone;

    // Bot: How far to move the point in the mesh's reference pose (Z up), in centimetres; it then rides the bone.
    UPROPERTY(EditAnywhere, Category="FFX")
    FVector Offset = FVector::ZeroVector;
};

// Bot: Gives a MetaHuman stand-in FFX's model points (FFXPointSockets) as it registers, in the editor too, where they
// show as markers drawn over the body: each on a bone of its body or face mesh, placed as Points says. A point the
// stand-in authors itself is turned off here; with both, the lookup takes whichever it finds first.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXMetaHumanPointsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXMetaHumanPointsComponent();

    // Bot: The skeletal mesh component carrying the body, by name.
    UPROPERTY(EditAnywhere, Category="FFX")
    FName BodyMesh = TEXT("Body");

    // Bot: The skeletal mesh component carrying the head and face, by name.
    UPROPERTY(EditAnywhere, Category="FFX")
    FName FaceMesh = TEXT("Face");

    UPROPERTY(EditAnywhere, EditFixedSize, Category="FFX", meta=(TitleProperty="Point"))
    TArray<FFFXMetaHumanPoint> Points;

    virtual void OnRegister() override;

private:
    USkeletalMeshComponent* FindMesh(FName Name) const;
    bool Give(const FFFXMetaHumanPoint& Spec, USkeletalMeshComponent& Mesh, FString& OutProblem);
    USceneComponent* MakePoint(FName Name);
    void ReportOnce(const FString& Problem) const;
};
