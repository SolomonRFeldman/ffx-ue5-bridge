#pragma once

#include "CoreMinimal.h"
#include "Input/FFXKeyBindingsChannel.h"
#include "Settings/FFXSettingSource.h"

class UFFXGameUserSettings;

// Bot: FFX's own key bindings, the rows of its Esc menu's keyboard and controller pages in its own words, on Core's
// Keyboard and Controller pages; a keyboard action's second key is a row of its own. UE5's game user settings keep the
// ones moved off FFX's defaults and give them to FFX as play starts and on Apply, as the Sound page's levels are.
class FFXGameBindingSettings : public IFFXSettingSource
{
public:
    explicit FFXGameBindingSettings(UFFXGameUserSettings& InUserSettings);

    // Bot: The setting that holds one of FFX's binding slots.
    static FName KeyOf(EFFXBindingDevice Device, int32 Slot);

    virtual FName GetOwner() const override;
    virtual TArray<FFFXSettingDefinition> GetSettings() const override;
    virtual bool Has(FName Key) const override;
    virtual FFFXSettingValue GetValue(FName Key) const override;
    virtual void SetValue(FName Key, const FFFXSettingValue& Value) override;
    virtual void Apply() override;

private:
    struct FBoundSlot
    {
        EFFXBindingDevice Device;
        FFXBindingSlot Slot;
    };

    TOptional<FBoundSlot> FindSlot(FName Key) const;
    void SendToFFX();

    UFFXGameUserSettings& UserSettings;
    FFXKeyBindingsChannel Channel;
};
