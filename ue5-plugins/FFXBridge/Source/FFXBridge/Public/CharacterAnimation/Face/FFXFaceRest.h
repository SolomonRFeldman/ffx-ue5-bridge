#pragma once

#include "CoreMinimal.h"
#include "FFXFaceRest.generated.h"

// A part of an FFX close-up face, played by one joint of each close-up model's face rig.
UENUM()
enum class EFFXFaceRole : uint8
{
    Jaw,
    LowerLip,
    CornerL     UMETA(DisplayName = "Mouth Corner L"),
    CornerR     UMETA(DisplayName = "Mouth Corner R"),
    BrowInnerL,
    BrowInnerR,
    BrowOuterL,
    BrowOuterR,
    UpperLidL,
    UpperLidR,
    LowerLidL,
    LowerLidR,
    EyeL,
    EyeR,
    Count       UMETA(Hidden)
};

// How far a role's spot sits from where the model's neutral face would put it, in eye spacings (the distance between
// the eye sockets), along the face's axes.
USTRUCT()
struct FFXBRIDGE_API FFFXFaceOffset
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXFaceRole Role = EFFXFaceRole::CornerL;

    UPROPERTY(EditAnywhere, Category = "FFX")
    FVector Value = FVector::ZeroVector;
};

// One joint's share of a spot: the weight FFX's skin gives it there, and where that share of the skin sits at bind, from
// the face root along the face's axes, in eye spacings.
USTRUCT()
struct FFXBRIDGE_API FFFXFaceCarrier
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXFaceRole Joint = EFFXFaceRole::Jaw;

    UPROPERTY(EditAnywhere, Category = "FFX")
    float Weight = 0.0f;

    UPROPERTY(EditAnywhere, Category = "FFX")
    FVector Anchor = FVector::ZeroVector;
};

// The spot a role stands for, moved as FFX's skin moves it: blended over the face joints that carry it. Whatever the
// weights leave rides the head and doesn't move on the face.
USTRUCT()
struct FFXBRIDGE_API FFFXFaceSpot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXFaceRole Role = EFFXFaceRole::Jaw;

    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXFaceCarrier> Carriers;
};

// A model's own face. Spots, how its skin carries each spot. Offsets, added to each spot's movement from the model's
// rest: most close-ups hold their face somewhere a neutral face doesn't. Expression, the curves its sculpted face holds
// at rest (Wakka's smile, Kimahri's scowl, Auron's scarred eye), under everything FFX moves. LidShutAt, the turn of its
// upper lid against its eyeball that shuts its eye: a narrow eye shuts sooner.
USTRUCT()
struct FFXBRIDGE_API FFFXFaceRest
{
    GENERATED_BODY()

    // The FFX model, such as c101.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FName Model;

    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXFaceSpot> Spots;

    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXFaceOffset> Offsets;

    UPROPERTY(EditAnywhere, Category = "FFX")
    TMap<FName, float> Expression;

    UPROPERTY(EditAnywhere, Category = "FFX", meta = (Units = "Degrees"))
    float LidShutAt = 15.5f;
};
