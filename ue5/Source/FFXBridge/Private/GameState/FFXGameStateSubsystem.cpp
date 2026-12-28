#include "GameState/FFXGameStateSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXGameStateSubsystem)

namespace
{
    // Bot: "Room" of UFFXRoomSubsystem.
    FString AreaOf(const UFFXGameStateSubsystem& Subsystem)
    {
        FString Area = Subsystem.GetClass()->GetName();
        Area.RemoveFromStart(TEXT("FFX"));
        Area.RemoveFromEnd(TEXT("Subsystem"));
        return Area;
    }

    FString DescribeArea(const FString& Wanted, const UWorld* World)
    {
        if (!World || !World->HasBegunPlay()) return TEXT("no game is playing");

        TArray<FString> Areas;
        for (const UFFXGameStateSubsystem* Subsystem : World->GetSubsystemArrayCopy<UFFXGameStateSubsystem>())
        {
            const FString Area = AreaOf(*Subsystem);
            if (Area.Equals(Wanted, ESearchCase::IgnoreCase)) return FString::Printf(TEXT("%s\n%s"), *Area, *Subsystem->Describe());
            Areas.Add(Area);
        }
        return FString::Printf(TEXT("name one of: %s"), *FString::Join(Areas, TEXT(", ")));
    }

    FAutoConsoleCommandWithWorldAndArgs ShowGameStateCommand(
        TEXT("ffx.ShowGameState"), TEXT("ffx.ShowGameState <subsystem>: shows what one of the game state subsystems says now, e.g. room."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            constexpr float ShownSeconds = 10.0f;
            const FString Text = TEXT("[game-state] ") + DescribeArea(Args.IsEmpty() ? FString() : Args[0], World);
            UE_LOG(LogTemp, Display, TEXT("%s"), *Text);
            if (GEngine) GEngine->AddOnScreenDebugMessage(INDEX_NONE, ShownSeconds, FColor::White, Text, false);
        }));
}

bool UFFXGameStateSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXGameStateSubsystem::RaiseEvents()
{
}

FString UFFXGameStateSubsystem::Describe() const
{
    return FString();
}
