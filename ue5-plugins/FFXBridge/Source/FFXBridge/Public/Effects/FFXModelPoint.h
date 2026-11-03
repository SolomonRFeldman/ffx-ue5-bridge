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
    Head             = 1  UMETA(DisplayName = "Head (1)"),
    Face             = 2  UMETA(DisplayName = "Face (2)", ToolTip = "The front of the face; on monsters often the mouth."),
    Chest            = 3  UMETA(DisplayName = "Chest (3)", ToolTip = "Chest or neck; on monsters the body."),
    LeftHand         = 4  UMETA(DisplayName = "Left Hand (4)"),
    RightHand        = 5  UMETA(DisplayName = "Right Hand (5)"),
    Waist            = 6  UMETA(DisplayName = "Waist (6)"),
    LeftFoot         = 7  UMETA(DisplayName = "Left Foot (7)"),
    RightFoot        = 8  UMETA(DisplayName = "Right Foot (8)"),
    HeadPivot        = 9  UMETA(DisplayName = "Head Pivot (9)", ToolTip = "The head as FFX's look-at turns it."),
    WaistAlt         = 10 UMETA(DisplayName = "Waist (10)", ToolTip = "Almost always the same as Waist (6)."),
    RightEye         = 11 UMETA(DisplayName = "Right Eye (11)", ToolTip = "Only on the party's c1xx facial models."),
    LeftEye          = 12 UMETA(DisplayName = "Left Eye (12)", ToolTip = "Only on the party's c1xx facial models."),
    HeadTop          = 13 UMETA(DisplayName = "Top Of Head (13)"),
    WeaponHand       = 14 UMETA(DisplayName = "Weapon Hand (14)"),
    OffHand          = 15 UMETA(DisplayName = "Off Hand (15)", ToolTip = "Left forearm or hand."),
    BattleEffect     = 16 UMETA(DisplayName = "Battle Effect Centre (16)", ToolTip = "Where FFX attaches battle effects; chest on party models, body on monsters."),
    EffectCentre     = 17 UMETA(DisplayName = "Effect Centre (17)", ToolTip = "The point spells use most; chest on party models, body on monsters."),
    Point18          = 18 UMETA(DisplayName = "Point 18", ToolTip = "Set only on Tidus's c001 (left hand)."),
    RightShoulder    = 19 UMETA(DisplayName = "Right Shoulder (19)"),
    LeftShoulder     = 20 UMETA(DisplayName = "Left Shoulder (20)"),
    RightEyeAlt      = 21 UMETA(DisplayName = "Right Eye (21)", ToolTip = "Only on the party's c1xx facial models."),
};

namespace FFXModelPoints
{
    inline constexpr int32 Count = 22;
}
