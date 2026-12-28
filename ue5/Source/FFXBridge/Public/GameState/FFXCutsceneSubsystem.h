#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXCutsceneSubsystem.generated.h"

template <typename TRecord, typename TValue>
class TFFXStateView;

// Bot: The channel ffx.cutscene, from the mod's MovieRecord.cs. Number goes up with each movie.
USTRUCT()
struct FFFXMovieRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Number = 0;
    UPROPERTY() bool bPlaying = false;
    UPROPERTY() int32 Id = 0;
    UPROPERTY() FString Name;
    UPROPERTY() int32 Frame = 0;
};

// One of FFX's filmed movies.
USTRUCT(BlueprintType)
struct FFFXMovie
{
    GENERATED_BODY()

    // FFX's number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    // Its file's name, e.g. "OPN_us".
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    // The frame on show, or the last one shown.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Frame = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXMovieEvent, const FFFXMovie&, Movie);

// The movies FFX plays. A scene played by the characters themselves isn't told of.
UCLASS(MinimalAPI)
class UFFXCutsceneSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // The movie playing. False when there is none.
    UFUNCTION(BlueprintPure, Category = "FFX|Cutscene")
    FFXBRIDGE_API bool GetMovie(FFFXMovie& Movie) const;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Cutscene")
    FFFXMovieEvent OnMovieStarted;

    // The movie is over, or the player skipped it.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Cutscene")
    FFFXMovieEvent OnMovieEnded;

private:
    TPimplPtr<TFFXStateView<FFFXMovieRecord, FFFXMovieRecord>> Record;
    FFFXMovieRecord Told;
};
