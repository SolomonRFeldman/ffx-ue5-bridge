#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "FFXSettingDefinition.generated.h"

// Bot: What a setting holds; a menu picks its widget from this. Blueprint API: append only, never rename.
UENUM(BlueprintType)
enum class EFFXSettingKind : uint8
{
    Bool,
    Number,
    Choice,
    // Bot: A key binding: an Enhanced Input player-mappable key or one of FFX's own bindings, listed by the registry;
    // owners can't register one.
    Key,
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

    // Bot: False for a state the setting can be found in but never set to, such as Custom graphics quality.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    bool bChoosable = true;
};

// Bot: A setting is available only while the Choice setting Key holds one of Choices; with no Key, always. Blueprint API: append only, never rename.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXSettingCondition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Key;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    TArray<FName> Choices;
};

// Bot: Makes a Number setting show what another setting gives: the number for each choice of the Choice setting Key. With no
// Key, the setting has a value of its own. Blueprint API: append only, never rename.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXSettingDerivation
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Key;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    TMap<FName, double> Numbers;
};

// Bot: One value of any kind; only the field the setting's kind names is meaningful. Blueprint API: append only, never rename.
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

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FKey Key;

    static FFFXSettingValue OfBool(bool Value);
    static FFFXSettingValue OfNumber(double Value);
    static FFFXSettingValue OfChoice(FName Value);
    static FFFXSettingValue OfKey(const FKey& Value);
};

// Bot: A setting as its owner registers it. It describes what the value is, never how it is drawn. Blueprint API: append only, never rename.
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
    EFFXSettingKind Kind = EFFXSettingKind::Bool;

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

    // Bot: Key only: the keys it takes, EKeys::Invalid among them when it can be left without one; empty, any keyboard key.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    TArray<FKey> AcceptedKeys;

    // Bot: Key only: the setting holding the same action's second key, which a menu may show beside this one in place of
    // a row of its own.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName SecondKey;

    // Bot: Core only: a derived setting can't be changed, so a menu greys it out.
    UPROPERTY(BlueprintReadOnly, Category = "FFX|Settings")
    FFFXSettingDerivation DerivedFrom;

    // Bot: The heading a menu shows above this setting and those that follow it on its page with the same section; with none, no heading.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX|Settings")
    FName Section;

    bool IsDerived() const { return !DerivedFrom.Key.IsNone(); }

    // Bot: How far one step moves a Number.
    double Increment() const { return Step > 0.0 ? Step : (Max - Min) / 20.0; }

    // Bot: The step nearest to a Number, within its limits.
    double Snapped(double Number) const;

    bool Accepts(const FFFXSettingValue& Value) const;
    bool CanChoose(FName Id) const;
    static bool IsKeyboardKey(const FKey& Key);
    FString Describe(const FFFXSettingValue& Value) const;
};
