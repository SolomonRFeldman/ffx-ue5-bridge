#pragma once

#include "CoreMinimal.h"
#include "FFXSettingDefinition.generated.h"

// Bot: What a setting holds; a menu picks its widget from this.
UENUM(BlueprintType)
enum class EFFXSettingKind : uint8
{
    Bool,
    Number,
    Choice,
};

// Bot: When a changed value takes effect, for a menu to say so and to decide when to commit it.
UENUM(BlueprintType)
enum class EFFXSettingApplies : uint8
{
    Immediately,
    OnApply,
    AfterRestart,
};

USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXSettingOption
{
    GENERATED_BODY()

    // Bot: Stable; what is saved.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Id;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FText Label;
};

// Bot: A setting is available only while the Choice setting Key holds one of Choices; with no Key, always.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXSettingCondition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Key;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    TArray<FName> Choices;
};

// Bot: One value of any kind; only the field the setting's kind names is meaningful.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXSettingValue
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    bool Bool = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    double Number = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Choice;

    static FFFXSettingValue OfBool(bool Value);
    static FFFXSettingValue OfNumber(double Value);
    static FFFXSettingValue OfChoice(FName Value);
};

// Bot: A setting as its owner registers it. It describes what the value is, never how it is drawn.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXSettingDefinition
{
    GENERATED_BODY()

    // Bot: Stable and namespaced by owner, e.g. core.display.frame_cap.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Key;

    // Bot: Filled in by the registry from the RegisterSetting call.
    UPROPERTY(BlueprintReadOnly, Category = "FFX|Settings")
    FName Owner;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Page;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    int32 Order = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FText Description;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    EFFXSettingKind Kind = EFFXSettingKind::Bool;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    EFFXSettingApplies Applies = EFFXSettingApplies::Immediately;

    // Bot: Number only.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    double Min = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    double Max = 1.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    double Step = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FText Units;

    // Bot: Choice only, in the order a menu lists them.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    TArray<FFFXSettingOption> Options;

    // Bot: What Reset returns to.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FFFXSettingValue Default;

    // Bot: While unavailable a menu greys it out; its value is kept but its owner doesn't use it.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FFFXSettingCondition AvailableWhen;

    // Bot: A preference such as Slider or Spinbox; menus may ignore it.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName WidgetHint;

    bool Accepts(const FFFXSettingValue& Value) const;
    bool HasOption(FName Id) const;
    FString Describe(const FFFXSettingValue& Value) const;
};
