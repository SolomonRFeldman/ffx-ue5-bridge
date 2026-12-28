#include "Levels/FFXRoomRoles.h"

#include "Engine/Level.h"
#include "GameFramework/Actor.h"
#include "Levels/FFXRoomReplacementComponent.h"
#include "Mods/FFXModLoadOrder.h"
#include "UObject/SoftObjectPath.h"

namespace
{
    FString ShapeKey(const FString& LevelName, const FString& Shape) { return TEXT("shape ") + LevelName / Shape; }
    FString PartKey(const FString& Part) { return TEXT("part ") + Part; }
    FString ActorKey(const FString& Path) { return TEXT("actor ") + Path; }

    bool ClaimsPart(const FFXRoomActorClaims& Claims, EFFXRoomPart Part)
    {
        return Claims.RoomParts.Contains(FFXRoomReplacementSummary::PartName(Part));
    }

    // Bot: FFX keeps a room's painted layers in their own cluster under the room's "2d" folder; an empty shape name tells
    // the mod to match everything in it.
    TPair<FString, FString> BackdropOf(const FString& LevelName) { return { LevelName / TEXT("2d"), FString() }; }

    // Bot: FFX draws everyone's shadow as one mesh, which has no name of its own; the mod knows it by its shader's.
    TPair<FString, FString> CharacterShadowsOf(const FString& LevelName) { return { LevelName, TEXT("ChrY0Shadow") }; }

    // Bot: One actor and what it claims. Claims is null for an actor with no FFX Replacement that another mod replaces.
    struct FClaimant
    {
        int32 LevelIndex = INDEX_NONE;
        FName Actor;
        FString OwnKey;
        TArray<FString> Keys;
        const FFXRoomActorClaims* Claims = nullptr;
    };

    struct FSettlement
    {
        TArray<TSet<FName>> Leaving;
        TArray<TPair<FString, FString>> Hidden;
        TSet<EFFXRoomPart> Parts;
        // Bot: Set where the room's actors are realized: the models left to FFX.
        TOptional<TSet<FString>> LeftToFFX;
        TArray<FString> Notes;
    };

    class FRoomSettler
    {
    public:
        explicit FRoomSettler(const TArray<FFXRoomLevelAsset>& InLevels) : Levels(InLevels) {}

        FSettlement Settle()
        {
            Settlement.Leaving.SetNum(Levels.Num());
            GatherClaimants();
            Claimants.StableSort([this](const FClaimant& A, const FClaimant& B) { return PriorityOf(A) > PriorityOf(B); });
            for (int32 Index = 0; Index < Claimants.Num(); ++Index) Claim(Index);
            return MoveTemp(Settlement);
        }

    private:
        const TArray<FFXRoomLevelAsset>& Levels;
        TArray<FClaimant> Claimants;
        TMap<FString, int32> Holders;
        FSettlement Settlement;

        int32 PriorityOf(const FClaimant& Claimant) const { return Levels[Claimant.LevelIndex].Priority; }

        FString Describe(const FClaimant& Claimant) const
        {
            return FString::Printf(TEXT("%s's %s"), *FFXModLoadOrder::MountRootOf(Levels[Claimant.LevelIndex].PackageName),
                                   *Claimant.Actor.ToString());
        }

        void GatherClaimants()
        {
            for (int32 LevelIndex = 0; LevelIndex < Levels.Num(); ++LevelIndex)
            {
                if (!Levels[LevelIndex].Claims) continue;
                for (const FFXRoomActorClaims& Claims : *Levels[LevelIndex].Claims)
                {
                    if (!Claims.ShapeNames.IsEmpty() && !FFXRoomLevelDiscovery::IsLevelOfRoom(Levels[LevelIndex].PackageName, Claims.LevelName))
                    {
                        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [room-roles] %s claims %s's shapes but isn't in a level of that room; its claims are ignored"),
                               *Claims.Actor.ToString(), *Claims.LevelName);
                        continue;
                    }
                    FClaimant& Claimant = Claimants.AddDefaulted_GetRef();
                    Claimant.LevelIndex = LevelIndex;
                    Claimant.Actor = Claims.Actor;
                    Claimant.Claims = &Claims;
                    for (const FString& Part : Claims.RoomParts) Claimant.Keys.Add(PartKey(Part));
                    for (const FString& Shape : Claims.ShapeNames) Claimant.Keys.Add(ShapeKey(Claims.LevelName, Shape));
                    for (const FString& Replaced : Claims.ReplacedActors) Claimant.Keys.Add(ActorKey(Replaced));
                }
            }

            const int32 WithComponents = Claimants.Num();
            for (int32 Index = 0; Index < WithComponents; ++Index)
            {
                const FString By = Describe(Claimants[Index]);
                for (const FString& Replaced : Claimants[Index].Claims->ReplacedActors) AddReplacedActor(Replaced, By);
            }
        }

        // Bot: The replaced actor claims itself for its own mod, so only a higher mod takes it.
        void AddReplacedActor(const FString& Path, const FString& By)
        {
            const FSoftObjectPath ObjectPath(Path);
            const int32 LevelIndex = Levels.IndexOfByPredicate([&ObjectPath](const FFXRoomLevelAsset& Level)
            {
                return Level.PackageName == ObjectPath.GetLongPackageName();
            });
            if (LevelIndex == INDEX_NONE)
            {
                Settlement.Notes.Add(FString::Printf(TEXT("%s replaces %s, which isn't in a listed room level of this room"),
                                                     *By, *Path));
                return;
            }

            FString Unused, ActorName;
            if (!ObjectPath.GetSubPathString().Split(TEXT("."), &Unused, &ActorName, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
            {
                ActorName = ObjectPath.GetSubPathString();
            }

            FClaimant* Own = Claimants.FindByPredicate([LevelIndex, &ActorName](const FClaimant& Claimant)
            {
                return Claimant.LevelIndex == LevelIndex && Claimant.Actor == FName(*ActorName);
            });
            if (!Own)
            {
                Own = &Claimants.AddDefaulted_GetRef();
                Own->LevelIndex = LevelIndex;
                Own->Actor = FName(*ActorName);
            }
            Own->OwnKey = ActorKey(Path);
            Own->Keys.AddUnique(Own->OwnKey);
        }

        void Claim(int32 Index)
        {
            const FClaimant& Claimant = Claimants[Index];
            TArray<FString> Lost;
            for (const FString& Key : Claimant.Keys)
            {
                const int32* Holder = Holders.Find(Key);
                if (!Holder || PriorityOf(Claimants[*Holder]) == PriorityOf(Claimant)) continue;

                Lost.Add(Key);
                Settlement.Notes.Add(FString::Printf(TEXT("%s gives %s to %s"), *Describe(Claimant), *Key, *Describe(Claimants[*Holder])));
            }

            const bool bClaimsOnly = Claimant.Claims && Claimant.Claims->bClaimsOnly;
            if (!Lost.IsEmpty() && (!bClaimsOnly || Lost.Contains(Claimant.OwnKey)))
            {
                Settlement.Leaving[Claimant.LevelIndex].Add(Claimant.Actor);
                return;
            }

            for (const FString& Key : Claimant.Keys)
            {
                if (!Lost.Contains(Key) && !Holders.Contains(Key)) Holders.Add(Key, Index);
            }
            if (!Claimant.Claims || Claimant.Claims->bKeepFFXDrawing) return;

            AddKeptParts(Claimant, Lost);

            if (KeepsPart(Claimant, Lost, EFFXRoomPart::RealizedActors))
            {
                if (!Settlement.LeftToFFX) Settlement.LeftToFFX.Emplace();
                Settlement.LeftToFFX->Append(Claimant.Claims->ModelsLeftToFFX);
            }

            for (const FString& Shape : Claimant.Claims->ShapeNames)
            {
                if (!Lost.Contains(ShapeKey(Claimant.Claims->LevelName, Shape)))
                {
                    Settlement.Hidden.AddUnique({ Claimant.Claims->LevelName, Shape });
                }
            }

            const FString Room = FFXRoomLevelDiscovery::FFXLevelNameOf(Levels[Claimant.LevelIndex].PackageName);
            if (Room.IsEmpty()) return;

            if (KeepsPart(Claimant, Lost, EFFXRoomPart::Backdrop)) Settlement.Hidden.AddUnique(BackdropOf(Room));
            if (KeepsPart(Claimant, Lost, EFFXRoomPart::CharacterShadows)) Settlement.Hidden.AddUnique(CharacterShadowsOf(Room));
        }

        void AddKeptParts(const FClaimant& Claimant, const TArray<FString>& Lost)
        {
            for (const EFFXRoomPart Part : TEnumRange<EFFXRoomPart>())
            {
                if (KeepsPart(Claimant, Lost, Part)) Settlement.Parts.Add(Part);
            }
        }

        static bool KeepsPart(const FClaimant& Claimant, const TArray<FString>& Lost, EFFXRoomPart Part)
        {
            return ClaimsPart(*Claimant.Claims, Part) && !Lost.Contains(PartKey(FFXRoomReplacementSummary::PartName(Part)));
        }
    };

    // Bot: Every room with a claim that reaches past its own level: what FFX draws there, or how its actors show.
    TMap<FString, FSettlement> SettleRooms(const TArray<FFXRoomLevelAsset>& RoomLevels)
    {
        TSet<FString> Rooms;
        for (const FFXRoomLevelAsset& Level : RoomLevels)
        {
            if (!Level.Claims) continue;
            for (const FFXRoomActorClaims& Claims : *Level.Claims)
            {
                if (!Claims.ShapeNames.IsEmpty()) Rooms.Add(Claims.LevelName);
                if (ClaimsPart(Claims, EFFXRoomPart::Backdrop) || ClaimsPart(Claims, EFFXRoomPart::CharacterShadows)
                    || ClaimsPart(Claims, EFFXRoomPart::RealizedActors))
                {
                    Rooms.Add(FFXRoomLevelDiscovery::FFXLevelNameOf(Level.PackageName));
                }
            }
        }
        Rooms.Remove(FString());

        TMap<FString, FSettlement> Settlements;
        for (const FString& Room : Rooms)
        {
            const TArray<FFXRoomLevelAsset> Levels = RoomLevels.FilterByPredicate([&Room](const FFXRoomLevelAsset& Level)
            {
                return FFXRoomLevelDiscovery::IsLevelOfRoom(Level.PackageName, Room);
            });
            Settlements.Add(Room, FRoomSettler(Levels).Settle());
        }
        return Settlements;
    }
}

TArray<TSet<FName>> FFXRoomRoles::Resolve(const TArray<FFXRoomLevelAsset>& Levels)
{
    FSettlement Settlement = FRoomSettler(Levels).Settle();
    for (const FString& Note : Settlement.Notes) UE_LOG(LogTemp, Log, TEXT("FFXBridge: [room-roles] %s"), *Note);
    return MoveTemp(Settlement.Leaving);
}

TArray<TSet<FName>> FFXRoomRoles::Leaving(const TArray<FFXRoomLevelAsset>& Levels)
{
    return FRoomSettler(Levels).Settle().Leaving;
}

TSet<EFFXRoomPart> FFXRoomRoles::KeptParts(const TArray<FFXRoomLevelAsset>& Levels)
{
    return FRoomSettler(Levels).Settle().Parts;
}

TArray<TPair<FString, FString>> FFXRoomRoles::KeptShapes(const TArray<FFXRoomLevelAsset>& RoomLevels)
{
    TArray<TPair<FString, FString>> Shapes;
    for (const TPair<FString, FSettlement>& Room : SettleRooms(RoomLevels))
    {
        for (const TPair<FString, FString>& Shape : Room.Value.Hidden) Shapes.AddUnique(Shape);
    }
    return Shapes;
}

TMap<FString, TSet<FString>> FFXRoomRoles::RealizedRooms(const TArray<FFXRoomLevelAsset>& RoomLevels)
{
    TMap<FString, TSet<FString>> Rooms;
    for (const TPair<FString, FSettlement>& Room : SettleRooms(RoomLevels))
    {
        if (Room.Value.LeftToFFX) Rooms.Add(Room.Key, *Room.Value.LeftToFFX);
    }
    return Rooms;
}

void FFXRoomRoles::RemoveLeaving(ULevel& Level, const TSet<FName>& Leaving)
{
    if (Leaving.IsEmpty()) return;

    const TArray<AActor*> Actors = Level.Actors;
    for (AActor* Actor : Actors)
    {
        if (!IsValid(Actor) || !Leaving.Contains(Actor->GetFName())) continue;

        UE_LOG(LogTemp, Log, TEXT("FFXBridge: [room-roles] %s leaves %s"),
               *Actor->GetName(), *FFXModLoadOrder::MountRootOf(Level.GetOutermost()->GetName()));
        Actor->Destroy();
    }
}
