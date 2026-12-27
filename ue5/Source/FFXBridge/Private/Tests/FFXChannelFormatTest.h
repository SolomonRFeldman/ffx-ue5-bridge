#pragma once

#include "CoreMinimal.h"
#include "FFXChannelFormatTest.generated.h"

USTRUCT()
struct FFFXFormatTestPlayer
{
    GENERATED_BODY()

    UPROPERTY() FString Name;
    UPROPERTY() FVector Position = FVector::ZeroVector;
    UPROPERTY() TArray<int32> Goals;
};

USTRUCT()
struct FFFXFormatTestMatch
{
    GENERATED_BODY()

    UPROPERTY() int32 HomeScore = 0;
    UPROPERTY() uint8 Half = 0;
    UPROPERTY() float Clock = 0.0f;
    UPROPERTY() bool bOvertime = false;
    UPROPERTY() TArray<FFFXFormatTestPlayer> Players;
    UPROPERTY() int32 AwayScore = 0;
};

// Bot: Asks for less, in another order and in wider types.
USTRUCT()
struct FFFXFormatTestSummary
{
    GENERATED_BODY()

    UPROPERTY() int64 AwayScore = 0;
    UPROPERTY() double Clock = 0.0;
    UPROPERTY() bool bOvertime = false;
    UPROPERTY() int32 Half = 0;
};

USTRUCT()
struct FFFXFormatTestWrongType
{
    GENERATED_BODY()

    UPROPERTY() FString HomeScore;
};

UENUM()
enum class EFFXFormatTestSide : uint8 { Home, Away };

// Bot: As a C# enum is sent, which takes an int unless it says otherwise.
USTRUCT()
struct FFFXFormatTestSentEnum
{
    GENERATED_BODY()

    UPROPERTY() int32 Side = 0;
    UPROPERTY() TArray<int32> Kicks;
};

USTRUCT()
struct FFFXFormatTestEnum
{
    GENERATED_BODY()

    UPROPERTY() EFFXFormatTestSide Side = EFFXFormatTestSide::Home;
    UPROPERTY() TArray<EFFXFormatTestSide> Kicks;
};

USTRUCT()
struct FFFXFormatTestNotSent
{
    GENERATED_BODY()

    UPROPERTY() int32 HomeScore = 0;
    UPROPERTY() int32 Penalties = 0;
};
