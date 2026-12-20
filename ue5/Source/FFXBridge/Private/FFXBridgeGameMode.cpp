#include "FFXBridgeGameMode.h"

#include "GameFramework/SpectatorPawn.h"

AFFXBridgeGameMode::AFFXBridgeGameMode()
{
    DefaultPawnClass = ASpectatorPawn::StaticClass();
}
