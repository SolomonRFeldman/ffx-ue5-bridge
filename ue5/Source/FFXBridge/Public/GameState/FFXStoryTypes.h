#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "FFXStoryTypes.generated.h"

// Bot: The enums whose entries are a bit of FFX's have them in the order of the bits.

// The places a sphere of Jecht's, Braska's or Auron's lies in.
UENUM(BlueprintType)
enum class EFFXJechtSphere : uint8
{
    BesaidVillage,
    ThunderPlains,
    Moonflow,
    MiihenHighroad,
    LucaStadium,
    SSLiki,
    MtGagazet,
    MacalaniaWoods,
    MushroomRockRoad,
};

// The aeons the story can be finished without.
UENUM(BlueprintType)
enum class EFFXOptionalAeon : uint8
{
    Anima,
    Yojimbo,
    MagusSisters,
};

// The places the airship's list gains or loses. The towns and roads always on it aren't here. FFX lists two Besaid Ruins, each
// opened by a password of its own.
UENUM(BlueprintType)
enum class EFFXAirshipPlace : uint8
{
    BaajTemple,
    Sin,
    OmegaRuins,
    Highbridge,
    BesaidRuins1,
    MushroomRock,
    BesaidRuins2,
    BesaidFalls,
    MiihenRuins,
    BattleSite,
    SanubiaSands,
    Penance,
};

// How far the player is with a character's celestial weapon: its crest makes it half powered, its sigil fully.
UENUM(BlueprintType)
enum class EFFXCelestialWeapon : uint8
{
    NotFound,
    Found,
    HalfPowered,
    FullyPowered,
};

// How FFX stores a script variable. FFX's own scripts name an offset and one of these, or a float.
UENUM(BlueprintType)
enum class EFFXVariableType : uint8
{
    UInt8,
    Int8,
    UInt16,
    Int16,
    Int32,
};

// A monster caught for the monster arena, and how many of it.
USTRUCT(BlueprintType)
struct FFFXCapture
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXMonster Monster;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Count = 0;
};
