#include "Effects/FFXEffectChannelReader.h"

FFXEffectChannelReader::FFXEffectChannelReader(const TCHAR* InSectionName, int32 InSectionSize)
    : SectionName(InSectionName)
    , SectionSize(InSectionSize)
{
}

bool FFXEffectChannelReader::IsPublished()
{
    if (!Section.IsOpen() && !Section.Open(SectionName, SectionSize, false)) return false;
    return Layout() != 0;
}
