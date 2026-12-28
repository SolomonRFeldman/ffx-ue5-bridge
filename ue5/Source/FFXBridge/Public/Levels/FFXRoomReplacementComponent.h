#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Misc/EnumRange.h"
#include "FFXRoomReplacementComponent.generated.h"

// The parts of an FFX room that aren't shapes.
UENUM(BlueprintType)
enum class EFFXRoomPart : uint8
{
    // FFX's lighting, baked into the room; UE5's sun, sky, clouds, fog, weather and wind stand in for it.
    Lighting,

    // FFX's painted scene: every flat layer of every painting in the room. The room's 3D shapes stay.
    // Some 3D rooms keep only an overlay here, such as the travel map; leave it unclaimed to keep that.
    Backdrop,

    // The shadows FFX draws under characters. They only show on FFX's own ground, so claim them once UE5 replaces all the
    // ground characters stand on.
    CharacterShadows,

    // The actors no stand-in claims, realized. FFX Realized Actors claims it.
    RealizedActors UMETA(Hidden)
};

ENUM_RANGE_BY_FIRST_AND_LAST(EFFXRoomPart, EFFXRoomPart::Lighting, EFFXRoomPart::RealizedActors);

// Says which of FFX's things in its room its actor stands in for: shapes, parts of the room such as its lighting, and
// other mods' actors. For each of them, the highest mod in the load order to claim it keeps it. An actor stays only if
// its mod keeps everything it claims, and otherwise leaves as its level loads; an actor with nothing to show (no
// components but this and its root) just gives up what it lost. Kept shapes, a kept backdrop and
// kept character shadows stop drawing in UE5.
UCLASS(ClassGroup = (FFX), DisplayName = "FFX Replacement", meta = (BlueprintSpawnableComponent),
       hidecategories = (Activation, AssetUserData, Collision, ComponentReplication, Cooking, Navigation, Replication, Tags))
class FFXBRIDGE_API UFFXRoomReplacementComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Bot: Read by outer rather than the actor's component list, which a level that hasn't joined the world yet may lack.
    static TArray<UFFXRoomReplacementComponent*> On(const AActor& Actor);

    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<EFFXRoomPart> RoomParts;

    // FFX's own name for the room whose shapes it lists, e.g. "map/bsil/bsil05".
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString LevelName;

    // The FFX shapes it stands in for, as authored in the room's file.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FString> ShapeNames;

    // Takes its shapes, backdrop and character shadows from lower mods without hiding them, so FFX draws them again.
    UPROPERTY(EditAnywhere, Category = "FFX")
    bool bKeepFFXDrawing = false;

    // Actors in lower mods' room levels for this room that this one replaces; list those mods as this mod's plugin
    // dependencies.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<TSoftObjectPtr<AActor>> ReplacedActors;
};
