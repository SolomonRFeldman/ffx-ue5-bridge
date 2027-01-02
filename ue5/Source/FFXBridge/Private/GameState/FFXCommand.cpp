#include "GameState/FFXCommand.h"

#include "GameState/FFXActionEffect.h"
#include "GameState/FFXTableRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXCommand)

UFFXCommand* UFFXCommand::Make(UObject& Keeper, const FFFXCommandRecord& Row)
{
    UFFXCommand* Command = NewObject<UFFXCommand>(&Keeper);
    Command->Row = MakePimpl<FFFXCommandRecord>(Row);
    Command->Effect = UFFXActionEffect::Make(*Command, Row.Effect);
    return Command;
}

int32 UFFXCommand::GetId() const { return Row->Id; }
FString UFFXCommand::GetName() const { return Row->Name; }
FString UFFXCommand::GetDescription() const { return Row->Description; }
EFFXCommandKind UFFXCommand::GetKind() const { return Row->Kind; }
int32 UFFXCommand::GetMpCost() const { return Row->MpCost; }
int32 UFFXCommand::GetOverdriveCost() const { return Row->OverdriveCost; }
UFFXActionEffect* UFFXCommand::GetEffect() const { return Effect; }
