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

// Bot: One joint's share of a spot: the weight FFX's skin gives it there, and where that share of the skin sits at
// bind, from the face root along the face's axes, in eye spacings (the distance between the eye sockets).
struct FFFXFaceCarrier
{
    EFFXFaceRole Joint;
    float Weight;
    FVector Anchor;
};

// Bot: The spot a role stands for, moved as FFX's skin moves it: blended over the face joints that carry it. Whatever
// the weights leave rides the head and doesn't move on the face.
struct FFFXFaceSpot
{
    EFFXFaceRole Role;
    TArray<FFFXFaceCarrier> Carriers;
};

// Bot: How far a role's spot sits from where the model's neutral face would put it, in eye spacings along the face's
// axes.
struct FFFXFaceOffset
{
    EFFXFaceRole Role;
    FVector Value;
};

// Bot: A model's own face. LidShutAt, the turn of its upper lid against its eyeball that shuts its eye: a narrow eye
// shuts sooner. Expression, the curves its sculpted face holds at rest (Wakka's smile, Kimahri's scowl, Auron's scarred
// eye), under everything FFX moves. Spots, how its skin carries each spot. Offsets, added to each spot's movement from
// the model's rest: most close-ups hold their face somewhere a neutral face doesn't.
struct FFFXFaceRest
{
    // Bot: The FFX model, such as c101.
    FName Model;
    float LidShutAt;
    TArray<TPair<FName, float>> Expression;
    TArray<FFFXFaceSpot> Spots;
    TArray<FFFXFaceOffset> Offsets;
};

// Bot: Each party close-up's face, for a MetaHuman, as ue5-tools/face-calibration/calibrate.py measures it.
const TArray<FFFXFaceRest>& MetaHumanFaceRest();
