#pragma once

#include "CoreMinimal.h"
#include "FFXModelPoint.generated.h"

// Bot: FFX's model points: the spots its effects are placed at, each a bone of the model chosen per model in
// its CHRDATA, one numbering for every model. Names are what the point usually is (party, NPCs, monsters);
// a model may put one elsewhere, e.g. Auron's right hand inside his coat. Left and right as the character faces.
UENUM(BlueprintType)
enum class EFFXModelPoint : uint8
{
    Root             = 0  UMETA(DisplayName = "Root (0)", ToolTip = "On the ground, at the model's origin. Every point a model doesn't define falls back here."),
    Head             = 1  UMETA(DisplayName = "Head (1)", ToolTip = "The top of the head: Head Pivot (9)'s bone raised to the top of the model."),
    Face             = 2  UMETA(DisplayName = "Face (2)", ToolTip = "The front of the face; on monsters often the mouth."),
    Chest            = 3  UMETA(DisplayName = "Chest (3)", ToolTip = "Chest or neck; on monsters the body."),
    LeftHand         = 4  UMETA(DisplayName = "Left Hand (4)"),
    RightHand        = 5  UMETA(DisplayName = "Right Hand (5)"),
    Waist            = 6  UMETA(DisplayName = "Waist (6)"),
    LeftFoot         = 7  UMETA(DisplayName = "Left Foot (7)"),
    RightFoot        = 8  UMETA(DisplayName = "Right Foot (8)"),
    HeadPivot        = 9  UMETA(DisplayName = "Head Pivot (9)", ToolTip = "The head's own bone, the one it turns on: Head (1)'s bone without Head's offset up to the top of the model."),
    WaistAlt         = 10 UMETA(DisplayName = "Waist (10)", ToolTip = "Waist (6)'s bone on every party model. A stand-in gives it as FFX_Waist."),
    RightEye         = 11 UMETA(DisplayName = "Right Eye (11)", ToolTip = "Only on the party's c1xx facial models."),
    LeftEye          = 12 UMETA(DisplayName = "Left Eye (12)", ToolTip = "Only on the party's c1xx facial models."),
    HeadInner        = 13 UMETA(DisplayName = "Inside Head (13)", ToolTip = "A bone of the head's, a few centimetres above Head Pivot (9), inside the skull. The exe never reads it."),
    WeaponHand       = 14 UMETA(DisplayName = "Weapon Hand (14)"),
    Armor            = 15 UMETA(DisplayName = "Armor (15)", ToolTip = "Where FFX hangs the party's armor: the left forearm (Lulu's left hand); Left Hand (4)'s bone on NPCs. A MetaHuman stand-in gives it on its armor_l bone."),
    BattleEffect     = 16 UMETA(DisplayName = "Battle Effect Centre (16)", ToolTip = "Where one of FFX's effect-program instructions places battle effects; chest on party models, body on monsters."),
    EffectCentre     = 17 UMETA(DisplayName = "Effect Centre (17)", ToolTip = "The point spells use most: Battle Effect Centre (16)'s bone on every party model. A stand-in gives it as FFX_BattleEffect."),
    LeftHandAlt      = 18 UMETA(DisplayName = "Left Hand (18)", ToolTip = "Set only on Tidus's c001, on Left Hand (4)'s bone. A stand-in gives it as FFX_LeftHand."),
    RightShoulder    = 19 UMETA(DisplayName = "Right Shoulder (19)"),
    LeftShoulder     = 20 UMETA(DisplayName = "Left Shoulder (20)"),
    RightEyeAlt      = 21 UMETA(DisplayName = "Right Eye (21)", ToolTip = "Only on the party's c1xx facial models, on a bone beside Right Eye (11)'s."),
};

namespace FFXModelPoints
{
    inline constexpr int32 Count = 22;

    // Bot: The point whose name a stand-in gives Point by: Point itself, or the point every FFX party model puts it
    // on the same bone as.
    inline EFFXModelPoint NamedAs(EFFXModelPoint Point)
    {
        switch (Point)
        {
            case EFFXModelPoint::WaistAlt:     return EFFXModelPoint::Waist;
            case EFFXModelPoint::EffectCentre: return EFFXModelPoint::BattleEffect;
            case EFFXModelPoint::LeftHandAlt:  return EFFXModelPoint::LeftHand;
            default:                           return Point;
        }
    }
}
