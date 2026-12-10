#include "CharacterAnimation/Face/FFXAnimNode_Face.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Face/FFXFaceCurves.h"
#include "CharacterAnimation/Face/FFXFacePreviewClip.h"
#include "CharacterAnimation/Face/FFXFaceSolver.h"
#include "CharacterAnimation/Face/FFXMetaHumanFace.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_Face)

namespace
{
    using FCurveWeights = std::initializer_list<TPair<const TCHAR*, float>>;

    FName Expression(const FString& Curve)
    {
        return FName(TEXT("CTRL_expressions_") + Curve);
    }

    struct FCarrierOf
    {
        EFFXFaceRole Joint;
        float Weight;
        FVector Anchor;
    };
    struct FSpotOf
    {
        EFFXFaceRole Role;
        std::initializer_list<FCarrierOf> Carriers;
    };

    FFFXFaceRest RestOf(const TCHAR* Model, float LidShutAt, FCurveWeights Held, std::initializer_list<FSpotOf> Spots,
                        std::initializer_list<TPair<EFFXFaceRole, FVector>> Offsets)
    {
        FFFXFaceRest Made;
        Made.Model = Model;
        Made.LidShutAt = LidShutAt;
        for (const TPair<const TCHAR*, float>& Curve : Held) Made.Expression.Add(Expression(Curve.Key), Curve.Value);
        for (const FSpotOf& Each : Spots)
        {
            FFFXFaceSpot& Spot = Made.Spots.AddDefaulted_GetRef();
            Spot.Role = Each.Role;
            for (const FCarrierOf& Carrier : Each.Carriers)
            {
                FFFXFaceCarrier& Into = Spot.Carriers.AddDefaulted_GetRef();
                Into.Joint = Carrier.Joint;
                Into.Weight = Carrier.Weight;
                Into.Anchor = Carrier.Anchor;
            }
        }
        for (const TPair<EFFXFaceRole, FVector>& Each : Offsets)
        {
            FFFXFaceOffset& Offset = Made.Offsets.AddDefaulted_GetRef();
            Offset.Role = Each.Key;
            Offset.Value = Each.Value;
        }
        return Made;
    }

    // Bot: Each party close-up's calibration, written by ue5-tools/face-calibration/calibrate.py (its README says what
    // each part measures); regenerate it there rather than editing it here.
    TArray<FFFXFaceRest> MetaHumanRest()
    {
        using enum EFFXFaceRole;
        return {
            RestOf(TEXT("c101"), 15.5f, { { TEXT("mouthCornerPullL"), 0.25f }, { TEXT("mouthCornerPullR"), 0.25f }, { TEXT("eyeCheekRaiseL"), 0.15f }, { TEXT("eyeCheekRaiseR"), 0.15f } }, {
                { Jaw, { { Jaw, 0.713f, FVector(0.002, 1.208, -0.976) }, { LowerLip, 0.216f, FVector(0.002, 1.058, -1.387) }, { CornerR, 0.014f, FVector(-0.37, 1.035, -1.233) }, { CornerL, 0.012f, FVector(0.356, 1.028, -1.234) } } },
                { LowerLip, { { LowerLip, 0.938f, FVector(0, 1.056, -1.392) }, { Jaw, 0.033f, FVector(0.006, 1.146, -1.356) }, { CornerL, 0.015f, FVector(0.29, 1.03, -1.303) }, { CornerR, 0.014f, FVector(-0.292, 1.036, -1.308) } } },
                { CornerL, { { CornerL, 0.262f, FVector(0.327, 0.963, -1.256) }, { Jaw, 0.226f, FVector(0.371, 0.979, -1.212) }, { LowerLip, 0.034f, FVector(0.312, 1.022, -1.292) } } },
                { CornerR, { { CornerR, 0.272f, FVector(-0.34, 0.973, -1.257) }, { Jaw, 0.252f, FVector(-0.379, 0.991, -1.223) }, { LowerLip, 0.031f, FVector(-0.315, 1.034, -1.301) } } },
                { LowerLidL, { { LowerLidL, 0.31f, FVector(0.564, 0.114, -1.298) }, { UpperLidL, 0.049f, FVector(0.695, 0.055, -1.211) } } },
                { LowerLidR, { { LowerLidR, 0.313f, FVector(-0.529, 0.148, -1.331) }, { UpperLidR, 0.017f, FVector(-0.678, 0.051, -1.206) } } },
                { BrowInnerL, { { BrowOuterL, 0.366f, FVector(0.281, -0.144, -1.517) }, { BrowInnerL, 0.241f, FVector(0.19, -0.099, -1.523) }, { UpperLidL, 0.014f, FVector(0.302, -0.046, -1.424) } } },
                { BrowInnerR, { { BrowOuterR, 0.504f, FVector(-0.275, -0.153, -1.52) }, { BrowInnerR, 0.249f, FVector(-0.233, -0.131, -1.522) }, { UpperLidR, 0.011f, FVector(-0.337, -0.054, -1.42) } } },
                { BrowOuterL, { { BrowOuterL, 0.807f, FVector(0.596, -0.277, -1.393) }, { UpperLidL, 0.05f, FVector(0.603, -0.143, -1.363) }, { BrowInnerL, 0.048f, FVector(0.334, -0.181, -1.514) } } },
                { BrowOuterR, { { BrowOuterR, 0.801f, FVector(-0.604, -0.272, -1.39) }, { UpperLidR, 0.063f, FVector(-0.666, -0.15, -1.319) }, { BrowInnerR, 0.05f, FVector(-0.331, -0.178, -1.514) } } },
            }, {
                { Jaw,        FVector(0, 0.011, -0.006) },
                { LowerLip,   FVector(0, 0.01, -0.005) },
                { CornerL,    FVector(0, 0.004, 0) },
                { CornerR,    FVector(0, 0.015, 0) },
                { LowerLidL,  FVector(0.005, 0, 0) },
                { LowerLidR,  FVector(-0.004, 0, 0) },
                { BrowInnerL, FVector(0.005, 0, 0) },
                { BrowInnerR, FVector(-0.007, -0.008, 0) },
                { BrowOuterL, FVector(0.011, 0, 0.004) },
                { BrowOuterR, FVector(-0.011, 0, 0.005) },
            }),
            RestOf(TEXT("c102"), 30.0f, {  }, {
                { Jaw, { { Jaw, 0.609f, FVector(-0.002, 1.225, -1.163) }, { LowerLip, 0.27f, FVector(-0.002, 1.081, -1.437) }, { CornerR, 0.022f, FVector(-0.288, 1.02, -1.362) }, { CornerL, 0.02f, FVector(0.275, 1.04, -1.361) } } },
                { LowerLip, { { LowerLip, 0.799f, FVector(0, 1.057, -1.46) }, { Jaw, 0.126f, FVector(-0.006, 1.133, -1.401) }, { CornerR, 0.03f, FVector(-0.21, 1.032, -1.422) }, { CornerL, 0.028f, FVector(0.209, 1.044, -1.421) } } },
                { CornerL, { { Jaw, 0.316f, FVector(0.324, 0.999, -1.347) }, { CornerL, 0.204f, FVector(0.297, 0.99, -1.38) }, { LowerLip, 0.14f, FVector(0.266, 1.034, -1.392) } } },
                { CornerR, { { Jaw, 0.322f, FVector(-0.322, 0.988, -1.353) }, { CornerR, 0.28f, FVector(-0.299, 0.984, -1.377) }, { LowerLip, 0.121f, FVector(-0.275, 1.014, -1.39) } } },
                { LowerLidL, { { LowerLidL, 0.926f, FVector(0.568, 0.083, -1.345) } } },
                { LowerLidR, { { LowerLidR, 0.86f, FVector(-0.558, 0.089, -1.311) } } },
                { BrowInnerL, { { BrowInnerL, 0.342f, FVector(0.269, -0.212, -1.521) }, { BrowOuterL, 0.259f, FVector(0.3, -0.219, -1.517) }, { UpperLidL, 0.024f, FVector(0.325, -0.149, -1.446) } } },
                { BrowInnerR, { { BrowInnerR, 0.357f, FVector(-0.263, -0.203, -1.515) }, { BrowOuterR, 0.197f, FVector(-0.315, -0.231, -1.521) }, { UpperLidR, 0.022f, FVector(-0.291, -0.129, -1.44) } } },
                { BrowOuterL, { { BrowOuterL, 0.433f, FVector(0.665, -0.246, -1.325) }, { BrowInnerL, 0.051f, FVector(0.328, -0.225, -1.511) }, { UpperLidL, 0.041f, FVector(0.695, -0.159, -1.28) } } },
                { BrowOuterR, { { BrowOuterR, 0.46f, FVector(-0.654, -0.265, -1.345) }, { BrowInnerR, 0.044f, FVector(-0.341, -0.236, -1.515) }, { UpperLidR, 0.029f, FVector(-0.61, -0.138, -1.337) } } },
            }, {
                { Jaw,        FVector(0, 0.013, -0.009) },
                { LowerLip,   FVector(0, 0.018, -0.019) },
                { CornerL,    FVector(0.003, 0.01, -0.006) },
                { CornerR,    FVector(-0.005, 0.011, -0.006) },
                { LowerLidL,  FVector(0.006, 0.007, -0.006) },
                { LowerLidR,  FVector(-0.006, 0.007, -0.006) },
                { BrowInnerL, FVector(0.004, -0.004, 0) },
                { BrowInnerR, FVector(-0.003, -0.004, 0) },
                { BrowOuterL, FVector(0.007, -0.004, 0) },
                { BrowOuterR, FVector(-0.007, -0.004, 0) },
            }),
            RestOf(TEXT("c103"), 12.5f, { { TEXT("eyeBlinkR"), 1.0f }, { TEXT("browDownL"), 0.3f }, { TEXT("browDownR"), 0.3f } }, {
                { Jaw, { { Jaw, 0.696f, FVector(-0.02, 1.412, -0.96) }, { LowerLip, 0.222f, FVector(-0.001, 1.163, -1.437) }, { CornerL, 0.027f, FVector(0.363, 1.131, -1.274) }, { CornerR, 0.026f, FVector(-0.427, 1.147, -1.241) } } },
                { LowerLip, { { LowerLip, 0.834f, FVector(-0.001, 1.143, -1.443) }, { CornerL, 0.068f, FVector(0.263, 1.117, -1.34) }, { Jaw, 0.05f, FVector(-0.005, 1.262, -1.41) }, { CornerR, 0.048f, FVector(-0.329, 1.135, -1.31) } } },
                { CornerL, { { CornerL, 0.448f, FVector(0.44, 1.098, -1.23) }, { Jaw, 0.216f, FVector(0.484, 1.102, -1.206) }, { LowerLip, 0.132f, FVector(0.384, 1.123, -1.238) } } },
                { CornerR, { { CornerR, 0.486f, FVector(-0.448, 1.099, -1.227) }, { Jaw, 0.265f, FVector(-0.483, 1.108, -1.206) }, { LowerLip, 0.089f, FVector(-0.386, 1.122, -1.238) } } },
                { LowerLidL, { { LowerLidL, 0.841f, FVector(0.531, 0.096, -1.334) } } },
                { LowerLidR, { { LowerLidR, 0.11f, FVector(-0.601, 0.093, -1.311) } } },
                { BrowInnerL, { { BrowOuterL, 0.415f, FVector(0.35, -0.129, -1.552) }, { BrowInnerL, 0.202f, FVector(0.336, -0.114, -1.548) } } },
                { BrowInnerR, { { BrowOuterR, 0.402f, FVector(-0.347, -0.139, -1.565) }, { BrowInnerR, 0.231f, FVector(-0.341, -0.126, -1.56) } } },
                { BrowOuterL, { { BrowOuterL, 0.39f, FVector(0.416, -0.177, -1.534) }, { BrowInnerL, 0.144f, FVector(0.361, -0.145, -1.555) } } },
                { BrowOuterR, { { BrowOuterR, 0.349f, FVector(-0.391, -0.213, -1.561) }, { BrowInnerR, 0.144f, FVector(-0.348, -0.16, -1.572) } } },
            }, {
                { Jaw,        FVector(0, 0.005, 0) },
                { LowerLip,   FVector(0, 0.007, 0) },
                { CornerL,    FVector(0.007, 0.008, -0.006) },
                { CornerR,    FVector(-0.008, 0.009, -0.006) },
                { LowerLidL,  FVector(0.012, 0.007, -0.004) },
                { BrowInnerL, FVector(0, -0.004, 0) },
                { BrowInnerR, FVector(0, -0.004, 0) },
                { BrowOuterL, FVector(0, 0, 0.006) },
                { BrowOuterR, FVector(0, 0, 0.005) },
            }),
            RestOf(TEXT("c104"), 23.0f, { { TEXT("browDownL"), 0.35f }, { TEXT("browDownR"), 0.35f } }, {
                { Jaw, { { Jaw, 0.943f, FVector(0, 1.475, -1.053) } } },
                { LowerLidL, { { LowerLidL, 0.863f, FVector(0.55, 0.099, -0.993) } } },
                { LowerLidR, { { LowerLidR, 0.873f, FVector(-0.552, 0.099, -0.991) } } },
                { BrowInnerL, { { BrowOuterL, 0.365f, FVector(0.379, -0.087, -1.255) }, { BrowInnerL, 0.303f, FVector(0.344, -0.039, -1.255) } } },
                { BrowInnerR, { { BrowOuterR, 0.354f, FVector(-0.392, -0.082, -1.245) }, { BrowInnerR, 0.346f, FVector(-0.369, -0.039, -1.238) } } },
                { BrowOuterL, { { BrowOuterL, 0.544f, FVector(0.373, -0.14, -1.269) }, { BrowInnerL, 0.24f, FVector(0.368, -0.107, -1.266) } } },
                { BrowOuterR, { { BrowOuterR, 0.533f, FVector(-0.37, -0.146, -1.272) }, { BrowInnerR, 0.261f, FVector(-0.379, -0.112, -1.261) } } },
            }, {
                { Jaw,        FVector(0, 0.007, 0) },
                { LowerLidL,  FVector(0.01, 0.006, -0.005) },
                { LowerLidR,  FVector(-0.01, 0.006, -0.005) },
                { BrowInnerR, FVector(0, 0, 0.005) },
                { BrowOuterR, FVector(0, 0, 0.006) },
            }),
            RestOf(TEXT("c105"), 12.0f, { { TEXT("mouthCornerPullL"), 0.4f }, { TEXT("mouthCornerPullR"), 0.4f } }, {
                { Jaw, { { Jaw, 0.679f, FVector(-0.002, 1.285, -0.887) }, { LowerLip, 0.225f, FVector(-0.006, 1.152, -1.264) }, { CornerL, 0.024f, FVector(0.478, 1.057, -1.084) }, { CornerR, 0.023f, FVector(-0.478, 1.058, -1.084) } } },
                { LowerLip, { { LowerLip, 0.84f, FVector(-0.002, 1.133, -1.291) }, { Jaw, 0.125f, FVector(-0.012, 1.182, -1.208) }, { CornerL, 0.018f, FVector(0.319, 1.096, -1.208) }, { CornerR, 0.017f, FVector(-0.307, 1.099, -1.212) } } },
                { CornerL, { { CornerL, 0.397f, FVector(0.497, 1, -1.107) }, { Jaw, 0.391f, FVector(0.509, 1.016, -1.081) }, { LowerLip, 0.038f, FVector(0.447, 1.056, -1.124) } } },
                { CornerR, { { CornerR, 0.395f, FVector(-0.499, 0.996, -1.109) }, { Jaw, 0.39f, FVector(-0.513, 1.014, -1.081) }, { LowerLip, 0.026f, FVector(-0.44, 1.055, -1.126) } } },
                { LowerLidL, { { LowerLidL, 0.988f, FVector(0.613, 0.043, -1.178) } } },
                { LowerLidR, { { LowerLidR, 0.988f, FVector(-0.613, 0.044, -1.18) } } },
                { BrowInnerL, { { BrowOuterL, 0.447f, FVector(0.296, -0.197, -1.365) }, { BrowInnerL, 0.158f, FVector(0.273, -0.179, -1.365) } } },
                { BrowInnerR, { { BrowOuterR, 0.433f, FVector(-0.298, -0.193, -1.364) }, { BrowInnerR, 0.158f, FVector(-0.272, -0.18, -1.366) } } },
                { BrowOuterL, { { BrowOuterL, 0.734f, FVector(0.539, -0.295, -1.331) }, { UpperLidL, 0.04f, FVector(0.581, -0.152, -1.248) }, { BrowInnerL, 0.028f, FVector(0.315, -0.234, -1.373) } } },
                { BrowOuterR, { { BrowOuterR, 0.748f, FVector(-0.569, -0.291, -1.322) }, { UpperLidR, 0.041f, FVector(-0.581, -0.152, -1.248) }, { BrowInnerR, 0.026f, FVector(-0.33, -0.219, -1.366) } } },
            }, {
                { Jaw,        FVector(0, 0.005, 0) },
                { LowerLip,   FVector(0, 0.006, 0) },
                { CornerL,    FVector(0.006, 0.007, -0.005) },
                { CornerR,    FVector(-0.006, 0.007, -0.005) },
                { LowerLidL,  FVector(0.013, 0.006, -0.004) },
                { LowerLidR,  FVector(-0.013, 0.006, -0.004) },
                { BrowOuterL, FVector(0, 0, 0.004) },
                { BrowOuterR, FVector(0, 0, 0.004) },
            }),
            RestOf(TEXT("c106"), 21.5f, {  }, {
                { Jaw, { { Jaw, 0.755f, FVector(0.015, 1.178, -1.049) }, { LowerLip, 0.199f, FVector(0.019, 1.068, -1.382) }, { CornerL, 0.025f, FVector(0.335, 1.019, -1.279) }, { CornerR, 0.021f, FVector(-0.317, 1.018, -1.279) } } },
                { LowerLip, { { LowerLip, 0.86f, FVector(0.015, 1.046, -1.399) }, { Jaw, 0.091f, FVector(0.032, 1.13, -1.338) }, { CornerL, 0.026f, FVector(0.203, 1.031, -1.369) }, { CornerR, 0.023f, FVector(-0.198, 1.028, -1.365) } } },
                { CornerL, { { CornerL, 0.395f, FVector(0.352, 0.967, -1.273) }, { Jaw, 0.395f, FVector(0.366, 0.99, -1.261) }, { LowerLip, 0.025f, FVector(0.243, 1.017, -1.346) } } },
                { CornerR, { { Jaw, 0.393f, FVector(-0.341, 0.992, -1.258) }, { CornerR, 0.365f, FVector(-0.324, 0.977, -1.268) }, { LowerLip, 0.03f, FVector(-0.239, 1.017, -1.336) } } },
                { LowerLidL, { { LowerLidL, 0.191f, FVector(0.23, 0.094, -1.331) } } },
                { LowerLidR, { { LowerLidR, 0.907f, FVector(-0.546, 0.076, -1.285) } } },
                { BrowInnerL, { { BrowOuterL, 0.277f, FVector(0.281, -0.104, -1.371) }, { BrowInnerL, 0.151f, FVector(0.271, -0.106, -1.378) }, { UpperLidL, 0.024f, FVector(0.307, -0.061, -1.332) } } },
                { BrowInnerR, { { BrowOuterR, 0.402f, FVector(-0.254, -0.171, -1.425) }, { BrowInnerR, 0.164f, FVector(-0.224, -0.153, -1.425) }, { UpperLidR, 0.012f, FVector(-0.255, -0.098, -1.373) } } },
                { BrowOuterL, { { BrowOuterL, 0.293f, FVector(0.313, -0.107, -1.353) }, { BrowInnerL, 0.145f, FVector(0.285, -0.104, -1.368) }, { UpperLidL, 0.025f, FVector(0.31, -0.062, -1.331) } } },
                { BrowOuterR, { { BrowOuterR, 0.593f, FVector(-0.456, -0.241, -1.385) }, { BrowInnerR, 0.054f, FVector(-0.295, -0.19, -1.421) }, { UpperLidR, 0.02f, FVector(-0.41, -0.142, -1.357) } } },
            }, {
                { Jaw,        FVector(0, 0.009, 0) },
                { LowerLip,   FVector(0, 0.01, 0) },
                { CornerL,    FVector(0.006, 0.004, -0.005) },
                { CornerR,    FVector(-0.007, 0.005, 0) },
                { LowerLidR,  FVector(0, 0.013, -0.012) },
                { BrowOuterR, FVector(0, 0, 0.008) },
            }),
            RestOf(TEXT("c107"), 18.5f, { { TEXT("mouthCornerPullL"), 0.3f }, { TEXT("mouthCornerPullR"), 0.3f } }, {
                { Jaw, { { Jaw, 0.847f, FVector(0.001, 1.265, -1.255) }, { LowerLip, 0.078f, FVector(0.002, 1.066, -1.547) }, { CornerR, 0.023f, FVector(-0.306, 1.07, -1.407) }, { CornerL, 0.02f, FVector(0.302, 1.074, -1.398) } } },
                { LowerLip, { { LowerLip, 0.514f, FVector(0, 1.046, -1.548) }, { Jaw, 0.419f, FVector(0.002, 1.065, -1.55) }, { CornerR, 0.035f, FVector(-0.159, 1.051, -1.527) }, { CornerL, 0.032f, FVector(0.149, 1.052, -1.53) } } },
                { CornerL, { { Jaw, 0.328f, FVector(0.344, 1.03, -1.412) }, { CornerL, 0.211f, FVector(0.326, 1.008, -1.453) }, { LowerLip, 0.027f, FVector(0.241, 1.045, -1.491) } } },
                { CornerR, { { Jaw, 0.303f, FVector(-0.341, 1.025, -1.432) }, { CornerR, 0.298f, FVector(-0.32, 1.01, -1.466) }, { LowerLip, 0.026f, FVector(-0.272, 1.043, -1.48) } } },
                { LowerLidL, { { LowerLidL, 0.558f, FVector(0.484, 0.151, -1.429) } } },
                { LowerLidR, { { LowerLidR, 0.558f, FVector(-0.484, 0.151, -1.429) } } },
                { BrowInnerL, { { BrowOuterL, 0.419f, FVector(0.293, -0.142, -1.557) }, { BrowInnerL, 0.221f, FVector(0.258, -0.124, -1.56) }, { UpperLidL, 0.03f, FVector(0.36, -0.098, -1.497) } } },
                { BrowInnerR, { { BrowOuterR, 0.446f, FVector(-0.293, -0.137, -1.554) }, { BrowInnerR, 0.233f, FVector(-0.255, -0.12, -1.558) }, { UpperLidR, 0.021f, FVector(-0.355, -0.081, -1.488) } } },
                { BrowOuterL, { { BrowOuterL, 0.672f, FVector(0.559, -0.225, -1.47) }, { BrowInnerL, 0.098f, FVector(0.35, -0.172, -1.55) }, { UpperLidL, 0.031f, FVector(0.48, -0.131, -1.479) } } },
                { BrowOuterR, { { BrowOuterR, 0.698f, FVector(-0.533, -0.219, -1.483) }, { BrowInnerR, 0.11f, FVector(-0.349, -0.166, -1.548) }, { UpperLidR, 0.02f, FVector(-0.485, -0.11, -1.468) } } },
            }, {
                { Jaw,        FVector(0, 0.01, 0) },
                { LowerLip,   FVector(0, 0.01, 0) },
                { CornerL,    FVector(0, 0, -0.007) },
                { CornerR,    FVector(-0.005, 0.003, -0.004) },
                { LowerLidL,  FVector(0, 0.008, -0.008) },
                { LowerLidR,  FVector(0, 0.008, -0.008) },
                { BrowOuterR, FVector(0, 0, 0.004) },
            }),
        };
    }
}

FFFXAnimNode_Face::FFFXAnimNode_Face()
    : Rest(MetaHumanRest())
{
}

void FFFXAnimNode_Face::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    FAnimNode_Base::Initialize_AnyThread(Context);
    if (!Runtime)
    {
        Runtime = MakeShared<FRuntime>();
        Runtime->Reader = MakeShared<FFFXFaceCurves>();
    }

    const USkeletalMeshComponent* Component = Context.AnimInstanceProxy->GetSkelMeshComponent();
    USkeletalMesh* Mesh = Component ? Component->GetSkeletalMeshAsset() : nullptr;
    if (Mesh == Runtime->SolvedMesh.Get() && Runtime->Solver) return;
    Runtime->SolvedMesh = Mesh;
    Runtime->Solver.Reset();
    if (!Mesh) return;

    FString Error;
    const TSharedPtr<FFFXMetaHumanFace> Face = FFFXMetaHumanFace::Load(*Mesh);
    if (Face) Runtime->Solver = FFFXFaceSolver::Measure(*Face, Error);
    else Error = TEXT("it carries no MetaHuman DNA");
    if (!Runtime->Solver) UE_LOG(LogTemp, Error, TEXT("[ffx-face] %s can't play FFX's face: %s"), *Mesh->GetPathName(), *Error);
}

void FFFXAnimNode_Face::PreUpdate(const UAnimInstance* InAnimInstance)
{
    if (!Runtime || !Runtime->Solver) return;
    Runtime->BoundMotion.Reset();
    Runtime->BoundPose = FFFXActorClipPose();

    const AActor* StandIn = InAnimInstance->GetOwningActor();
    UFFXActorHub* Hub = StandIn && StandIn->GetWorld() ? StandIn->GetWorld()->GetSubsystem<UFFXActorHub>() : nullptr;
    const FFFXActorHandle FfxActor = Hub ? Hub->GetBoundActor(StandIn) : FFFXActorHandle();
    Runtime->bBound = FfxActor.IsSet();
    if (Runtime->bBound && Hub->TryGetClipPose(FfxActor, Runtime->BoundPose)) Runtime->BoundMotion = Hub->GetMotionLibrary(FfxActor.ModelId);
}

void FFFXAnimNode_Face::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    if (!Runtime || !Runtime->Solver) return;
    Runtime->Curves.Reset();

    const FFFXModelSkeleton* Model = nullptr;
    if (Runtime->bBound)
    {
        if (!Runtime->BoundMotion || !Runtime->Reader->HasFace(Runtime->BoundMotion->GetModel())) return;
        Runtime->BoundPose.SampleJointPose(Runtime->JointPose);
        Model = &Runtime->BoundMotion->GetModel();
    }
#if WITH_EDITOR
    else
    {
        Model = SamplePreview(Context.GetDeltaTime());
    }
#endif
    if (Model) Runtime->Reader->Convert(*Model, Runtime->JointPose, *Runtime->Solver, Rest, Runtime->Curves);
}

#if WITH_EDITOR
const FFFXModelSkeleton* FFFXAnimNode_Face::SamplePreview(float DeltaSeconds)
{
    if (PreviewClip.FilePath != Runtime->PreviewPath)
    {
        Runtime->PreviewPath = PreviewClip.FilePath;
        Runtime->PreviewSeconds = 0.0;
        Runtime->Preview.Reset();

        FString Error;
        if (!Runtime->PreviewPath.IsEmpty()) Runtime->Preview = FFFXFacePreviewClip::Load(Runtime->PreviewPath, Error);
        if (!Runtime->PreviewPath.IsEmpty() && !Runtime->Preview) UE_LOG(LogTemp, Error, TEXT("[ffx-face] Preview Clip: %s"), *Error);
    }
    if (!Runtime->Preview) return nullptr;

    // Bot: Sampled before advancing, so the first update shows the clip's first frame.
    Runtime->Preview->Sample(Runtime->PreviewSeconds, Runtime->JointPose);
    Runtime->PreviewSeconds += DeltaSeconds;
    return &Runtime->Preview->GetModel();
}
#endif

void FFFXAnimNode_Face::Evaluate_AnyThread(FPoseContext& Output)
{
    Output.ResetToRefPose();
    if (!Runtime) return;
    for (const TPair<FName, float>& Curve : Runtime->Curves) Output.Curve.Set(Curve.Key, Curve.Value);
}

void FFFXAnimNode_Face::GatherDebugData(FNodeDebugData& DebugData)
{
    const TCHAR* Playing = !Runtime || Runtime->Curves.IsEmpty() ? TEXT("ref pose") : Runtime->bBound ? TEXT("playing FFX's face") : TEXT("previewing a clip");
    DebugData.AddDebugItem(FString::Printf(TEXT("%s (%s)"), *DebugData.GetNodeName(this), Playing));
}
