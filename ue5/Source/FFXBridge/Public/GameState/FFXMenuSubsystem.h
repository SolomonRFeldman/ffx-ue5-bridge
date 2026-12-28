#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXMenuSubsystem.generated.h"

template <typename TRecord, typename TValue>
class TFFXStateView;

// One of FFX's menus, with all of its screens.
UENUM(BlueprintType)
enum class EFFXMenu : uint8
{
    // New Game / Load Game.
    Title,
    // The menu the player opens on the field: Items, Equipment, Sphere Grid and the rest.
    Main,
    // Saving or loading a game.
    Save,
    // A character's commands in battle and the lists they lead to.
    Battle,
    // Another of FFX's full-screen menus, such as a shop.
    Other,
};

// The lists the menu subsystem can read.
UENUM(BlueprintType)
enum class EFFXMenuList : uint8
{
    // No list waits on the player, or it is in a screen that can't be read, such as those of the main menu's commands.
    None,
    Title,
    // The main menu's commands.
    MainCommands,
    // The saves to save over or load.
    SaveList,
    // A question the save screen asks.
    SaveConfirm,
    // A question another menu asks.
    Confirm,
    // A small list over another menu.
    Popup,
    // A battle list one column wide.
    BattleCommands,
    // A battle list two columns wide, such as magic and items.
    BattleGrid,
    // The members to swap in, in battle.
    PartyChange,
};

// A list in a menu, as it waits on the player.
USTRUCT(BlueprintType)
struct FFFXMenuList
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXMenuList Kind = EFFXMenuList::None;

    // The option the cursor is on. The first is 0.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Cursor = 0;

    // In the game's language.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FString> Options;

    bool operator==(const FFFXMenuList& Other) const { return Kind == Other.Kind && Cursor == Other.Cursor && Options == Other.Options; }
};

// Bot: The channel ffx.menu, from the mod's MenuRecord.cs.
USTRUCT()
struct FFFXMenuRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<EFFXMenu> Open;
    UPROPERTY() FFFXMenuList List;
    UPROPERTY() bool bHudShown = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXMenuEvent, EFFXMenu, Menu);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXMenuListEvent, const FFFXMenuList&, List);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXHudShownChanged, bool, bShown);

// FFX's own menus: which are open, what the player picks from in them, and whether FFX's interface shows. Choices in what
// characters say are the dialogue subsystem's, and FFX's pause is the session's.
UCLASS(MinimalAPI)
class UFFXMenuSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // Whether FFX has this menu open, on any of its screens.
    UFUNCTION(BlueprintPure, Category = "FFX|Menu")
    FFXBRIDGE_API bool IsOpen(EFFXMenu Menu) const;

    // Every menu FFX has open, none while the player just plays.
    UFUNCTION(BlueprintPure, Category = "FFX|Menu")
    FFXBRIDGE_API const TArray<EFFXMenu>& GetOpenMenus() const;

    // The list waiting on the player, with its options and cursor.
    UFUNCTION(BlueprintPure, Category = "FFX|Menu")
    FFXBRIDGE_API const FFFXMenuList& GetList() const;

    // False while the player has hidden all of FFX's interface, with F5.
    UFUNCTION(BlueprintPure, Category = "FFX|Menu")
    FFXBRIDGE_API bool IsHudShown() const;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Menu")
    FFFXMenuEvent OnOpened;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Menu")
    FFFXMenuEvent OnClosed;

    // The cursor moved, within a list or to another. The list is of kind None when the cursor left for a screen that can't be read,
    // or the menu closed.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Menu")
    FFFXMenuListEvent OnCursorMoved;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Menu")
    FFFXHudShownChanged OnHudShownChanged;

private:
    TPimplPtr<TFFXStateView<FFFXMenuRecord, FFFXMenuRecord>> Record;
    TOptional<FFFXMenuRecord> Told;
};
