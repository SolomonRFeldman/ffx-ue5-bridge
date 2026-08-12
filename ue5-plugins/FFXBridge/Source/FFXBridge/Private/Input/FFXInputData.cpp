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
    Channel.WriteUInt32(FFXInputOffsets::ButtonMask, State.ButtonMask);

    // Written last so a reader that only checks Frame for freshness never sees a torn write.
    Channel.WriteUInt32(FFXInputOffsets::Frame, ++FrameCounter);
}
