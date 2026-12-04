#include "Levels/FFXHiddenLevelUnloader.h"

#include "Engine/LevelStreamingDynamic.h"

void FFXHiddenLevelUnloader::Retire(ULevelStreamingDynamic& Level)
{
    Level.SetShouldBeVisible(false);
    Retiring.Add({ &Level });
}

void FFXHiddenLevelUnloader::Tick()
{
    // Bot: Unloading in the tick that hides a level lets that tick's garbage collection free assets only the level used
    // before the frame renders; UE 5.8's skinning scene extension then reads a freed skinned asset as it removes batched
    // (Dynamic Wind) primitives (SkinningSceneExtension.cpp, FreeBufferSpace) and crashes.
    for (int32 Index = Retiring.Num() - 1; Index >= 0; --Index)
    {
        FRetiringLevel& Level = Retiring[Index];
        if (!Level.Streaming.IsValid())
        {
            Retiring.RemoveAtSwap(Index);
            continue;
        }
        switch (Level.Streaming->GetLevelStreamingState())
        {
        case ELevelStreamingState::Removed:
        case ELevelStreamingState::Unloaded:
        case ELevelStreamingState::FailedToLoad:
            Level.Streaming->SetShouldBeLoaded(false);
            Retiring.RemoveAtSwap(Index);
            break;
        case ELevelStreamingState::LoadedNotVisible:
            if (Level.HiddenFrame == 0)
            {
                Level.HiddenFrame = GFrameCounter;
            }
            else if (GFrameCounter > Level.HiddenFrame)
            {
                Level.Streaming->SetShouldBeLoaded(false);
                Retiring.RemoveAtSwap(Index);
            }
            break;
        default:
            break;
        }
    }
}
