#include "GameState/FFXPartyMember.h"

#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXCommand.h"
#include "GameState/FFXGear.h"
#include "GameState/FFXInventorySubsystem.h"
#include "GameState/FFXOverdrive.h"
#include "GameState/FFXPartyState.h"
#include "GameState/FFXPartySubsystem.h"
#include "GameState/FFXStats.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartyMember)

UFFXPartyMember* UFFXPartyMember::Make(UFFXPartySubsystem& Party, const FFFXPartyState& State, int32 Id)
{
    UFFXPartyMember* Member = NewObject<UFFXPartyMember>(&Party);
    Member->State = &State;
    Member->Id = Id;
    Member->Stats = UFFXStats::Make(*Member, [Member]() -> const FFFXStatsRecord& { return Member->Now().Stats; });
    Member->Overdrive = NewObject<UFFXOverdrive>(Member);
    return Member;
}

const FFFXMemberRecord& UFFXPartyMember::Now() const { return State->Of(Id); }
const FFFXLearnedRecord& UFFXPartyMember::Learned() const { return State->LearnedBy(Id); }

int32 UFFXPartyMember::GetId() const { return Id; }

FString UFFXPartyMember::GetName() const
{
    const FFFXCharacterRecord* Character = State->Tables.Characters.Find(Id);
    return Character ? Character->Name : FString();
}

bool UFFXPartyMember::IsInParty() const { return Now().bInParty; }
bool UFFXPartyMember::IsInFrontline() const { return State->Party.Get().Frontline.Contains(Id); }

int32 UFFXPartyMember::GetHp() const { return Now().Hp; }
int32 UFFXPartyMember::GetMaxHp() const { return Now().MaxHp; }
int32 UFFXPartyMember::GetMp() const { return Now().Mp; }
int32 UFFXPartyMember::GetMaxMp() const { return Now().MaxMp; }
UFFXStats* UFFXPartyMember::GetStats() const { return Stats; }
UFFXOverdrive* UFFXPartyMember::GetOverdrive() const { return Overdrive; }
TArray<UFFXCommand*> UFFXPartyMember::GetAbilities() const { return State->Tables.Commands.Get(Learned().Commands); }
bool UFFXPartyMember::HasAbility(int32 CommandId) const { return Learned().Commands.Contains(CommandId); }
int32 UFFXPartyMember::GetAp() const { return Now().Ap; }
int32 UFFXPartyMember::GetApForNextSphereLevel() const { return Now().ApForNextSphereLevel; }
int32 UFFXPartyMember::GetSphereLevels() const { return Now().SphereLevels; }
int32 UFFXPartyMember::GetEnemiesDefeated() const { return Now().EnemiesDefeated; }

UFFXGear* UFFXPartyMember::GetWeapon() const { return FindWorn(false); }
UFFXGear* UFFXPartyMember::GetArmor() const { return FindWorn(true); }

TArray<UFFXActor*> UFFXPartyMember::GetActors() const
{
    return GetWorld()->GetSubsystem<UFFXActorSubsystem>()->GetActors().FilterByPredicate([this](const UFFXActor* Actor) { return Actor->GetPartyMember() == this; });
}

UFFXGear* UFFXPartyMember::FindWorn(bool bArmor) const
{
    const TArray<UFFXGear*> Gear = GetWorld()->GetSubsystem<UFFXInventorySubsystem>()->GetGear();
    UFFXGear* const* Worn = Gear.FindByPredicate([this, bArmor](const UFFXGear* Piece)
    {
        return Piece->IsEquipped() && Piece->IsArmor() == bArmor && Piece->GetPartyMember() == this;
    });
    return Worn ? *Worn : nullptr;
}
