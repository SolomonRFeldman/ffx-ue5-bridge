#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXKeyBindingsSubsystem.generated.h"

UENUM()
enum class EFFXBindingDevice : uint8
{
    Keyboard = 0,
    Pad = 1,
};

// Bot: One of FFX's binding slots: its index in FFX's config and FFX's default code there (a keyboard code or a pad
// semantic, 0 for none).
USTRUCT()
struct FFFXKeyBindingSlot
{
    GENERATED_BODY()

    UPROPERTY() int32 Slot = INDEX_NONE;
    UPROPERTY() int32 DefaultCode = 0;
};

// Bot: One action of FFX's Esc menu's keyboard or controller page, labelled in FFX's own text. Keyboard actions have
// a second slot.
USTRUCT()
struct FFFXKeyBindingRow
{
    GENERATED_BODY()

    UPROPERTY() EFFXBindingDevice Device = EFFXBindingDevice::Keyboard;
    UPROPERTY() TArray<FFFXKeyBindingSlot> Slots;
    UPROPERTY() FString Label;
};

// Bot: The channel ffx.key-bindings from FFX, by the names of the mod's KeyBindings.cs.
USTRUCT()
struct FFFXKeyBindingRows
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXKeyBindingRow> Rows;
};

USTRUCT()
struct FFFXKeyBinding
{
    GENERATED_BODY()

    UPROPERTY() int32 Slot = INDEX_NONE;
    UPROPERTY() int32 Code = 0;
};

// Bot: The channel ffx.key-bindings to FFX: every slot UE5's settings move off FFX's defaults. FFX puts any other slot
// back to its default.
USTRUCT()
struct FFFXKeyBindings
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXKeyBinding> Bindings;
};

// Bot: Gives FFX the bindings UE5's settings hold as play starts and when they are applied, and keeps the rows FFX shows,
// which come once FFX has loaded its config and text.
UCLASS()
class UFFXKeyBindingsSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return Rows.IsEmpty() && Super::IsTickable(); }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;

    void Apply();

    // Bot: Empty until they arrive.
    const TArray<FFFXKeyBindingRow>& GetRows() const { return Rows; }
    FSimpleMulticastDelegate OnRowsArrived;

private:
    TArray<FFFXKeyBindingRow> Rows;
};
