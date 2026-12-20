#include "Input/FFXInputData.h"

bool FFXSharedInputWriter::Open()
{
    return Channel.Open(FFX_INPUT_MEMORY_NAME, FFX_INPUT_MEMORY_SIZE, true);
}

void FFXSharedInputWriter::Close()
{
    Channel.Close();
}

void FFXSharedInputWriter::Write(const FFXInputState& State)
{
    Channel.WriteUInt32(FFXInputOffsets::PadButtons, State.PadButtons);
    for (int32 Axis = 0; Axis < UE_ARRAY_COUNT(State.Sticks); ++Axis)
    {
        Channel.WriteFloat(FFXInputOffsets::Sticks + Axis * sizeof(float), State.Sticks[Axis]);
    }
    for (int32 Word = 0; Word < FFXInputState::KeyboardWords; ++Word)
    {
        Channel.WriteUInt32(FFXInputOffsets::KeyboardKeys + Word * sizeof(uint32), State.KeyboardKeys[Word]);
    }

    // Bot: Written last so a reader that only checks Frame for freshness never sees a torn write.
    Channel.WriteUInt32(FFXInputOffsets::Frame, ++FrameCounter);
}
