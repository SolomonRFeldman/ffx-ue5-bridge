#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

enum class EFFXBindingDevice : uint8
{
    Keyboard = 0,
    Pad = 1,
};

// Bot: One of FFX's binding slots: its index in FFX's config and FFX's default code there (a keyboard code or a pad
// semantic, 0 for none).
struct FFXBindingSlot
{
    int32 Slot = INDEX_NONE;
    int32 DefaultCode = 0;

    bool IsShown() const { return Slot != INDEX_NONE; }
};

// Bot: One action of FFX's Esc menu's keyboard or controller page, labelled in FFX's own text. Keyboard actions have
// a second slot.
struct FFXBindingRow
{
    EFFXBindingDevice Device = EFFXBindingDevice::Keyboard;
    FFXBindingSlot Slots[2];
    FString Label;
};

struct FFXBinding
{
    int32 Slot = INDEX_NONE;
    int32 Code = 0;
};

// Bot: FFX's key bindings, through the mod's KeyBindingsChannel.cs: reads the rows FFX publishes, and gives FFX the
// bindings UE5's settings hold, which it keeps over its defaults.
class FFXBRIDGE_API FFXKeyBindingsChannel
{
public:
    bool Open();
    void Close();

    // Bot: False while FFX hasn't published its bindings.
    bool Read(TArray<FFXBindingRow>& OutRows) const;

    // Bot: Every slot UE5's settings move off FFX's defaults; FFX puts any other slot back to its default.
    void Write(TConstArrayView<FFXBinding> Bindings);

private:
    FFXSharedMemoryChannel Channel;
};
