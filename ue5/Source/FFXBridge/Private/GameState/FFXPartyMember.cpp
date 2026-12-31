#include "GameState/FFXPartyMember.h"

#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXGear.h"
#include "GameState/FFXInventorySubsystem.h"
#include "GameState/FFXPartyState.h"
#include "GameState/FFXPartySubsystem.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartyMember)

UFFXPartyMember* UFFXPartyMember::Make(UFFXPartySubsystem& Party, const FFFXPartyState& State, int32 Id)
{
    UFFXPartyMember* Member = NewObject<UFFXPartyMember>(&Party);
    Member->State = &State;
    Member->Id = Id;
    return Member;
}

const FFFXMemberRecord& UFFXPartyMember::Now() const { return State->Of(Id); }
const FFFXLearnedRecord& UFFXPartyMember::Learned() const { return State->LearnedBy(Id); }

int32 UFFXPartyMember::GetId() const { return Id; }
FString UFFXPartyMember::GetName() const { return State->Tables.Characters.Describe(Id).Name; }
bool UFFXPartyMember::IsInParty() const { return Now().bInParty; }
bool UFFXPartyMember::IsInFrontLine() const { return State->Party.Get().FrontLine.Contains(Id); }

int32 UFFXPartyMember::GetHp() const { return Now().Hp; }
int32 UFFXPartyMember::GetMaxHp() const { return Now().Stats.MaxHp; }
int32 UFFXPartyMember::GetMp() const { return Now().Mp; }
int32 UFFXPartyMember::GetMaxMp() const { return Now().Stats.MaxMp; }
int32 UFFXPartyMember::GetStrength() const { return Now().Stats.Strength; }
int32 UFFXPartyMember::GetDefense() const { return Now().Stats.Defense; }
int32 UFFXPartyMember::GetMagic() const { return Now().Stats.Magic; }
int32 UFFXPartyMember::GetMagicDefense() const { return Now().Stats.MagicDefense; }
int32 UFFXPartyMember::GetAgility() const { return Now().Stats.Agility; }
int32 UFFXPartyMember::GetLuck() const { return Now().Stats.Luck; }
int32 UFFXPartyMember::GetEvasion() const { return Now().Stats.Evasion; }
int32 UFFXPartyMember::GetAccuracy() const { return Now().Stats.Accuracy; }

float UFFXPartyMember::GetOverdriveGauge() const
{
    const FFFXMemberRecord& Character = Now();
    return Character.FullOverdriveCharge > 0 ? static_cast<float>(Character.OverdriveCharge) / Character.FullOverdriveCharge : 0.0f;
}

bool UFFXPartyMember::IsOverdriveReady() const { return GetOverdriveGauge() >= 1.0f; }
EFFXOverdriveMode UFFXPartyMember::GetOverdriveMode() const { return Now().OverdriveMode; }
TArray<EFFXOverdriveMode> UFFXPartyMember::GetLearnedOverdriveModes() const { return Learned().OverdriveModes; }
TArray<FFFXCommand> UFFXPartyMember::GetAbilities() const { return State->Tables.Commands.Describe(Learned().Commands); }
bool UFFXPartyMember::HasAbility(int32 CommandId) const { return Learned().Commands.Contains(CommandId); }
int32 UFFXPartyMember::GetAp() const { return Now().Ap; }
int32 UFFXPartyMember::GetSphereLevels() const { return Now().SphereLevels; }
int32 UFFXPartyMember::GetKills() const { return Now().Kills; }

UFFXGear* UFFXPartyMember::GetWeapon() const { return FindWorn(false); }
UFFXGear* UFFXPartyMember::GetArmor() const { return FindWorn(true); }

TArray<UFFXActor*> UFFXPartyMember::GetActors() const
{
    return GetWorld()->GetSubsystem<UFFXActorSubsystem>()->GetActors().FilterByPredicate([this](const UFFXActor* Actor) { return Actor->GetMember() == this; });
}

UFFXGear* UFFXPartyMember::FindWorn(bool bArmor) const
{
    const TArray<UFFXGear*> Gear = GetWorld()->GetSubsystem<UFFXInventorySubsystem>()->GetGear();
    UFFXGear* const* Worn = Gear.FindByPredicate([this, bArmor](const UFFXGear* Piece)
    {
        return Piece->IsEquipped() && Piece->IsArmor() == bArmor && Piece->GetOwner() == this;
    });
    return Worn ? *Worn : nullptr;
}
