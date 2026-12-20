#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: Publishes the suppression set to the mod over MMF as a versioned snapshot: a seqlock
// version (odd while writing), shape entry count, u16-length-prefixed UTF-8 (cluster path,
// shape name) pairs, then a field effect room count and per room a u16-length-prefixed UTF-8 level name, a u16 entry
// count and that many u16 fp entry indices, then a spell
// count and that many i32 magic ids, then a battle effect count and that many i32 FFXBattleEffectKey rule keys.
// Republished whole on every edit; the mod re-reads on version change.
class FFXBRIDGE_API FFXSuppressionChannel
{
public:
    static constexpr const TCHAR* ChannelName = TEXT("FFX_UE5_Suppression");
    static constexpr int32 ChannelSize = 256 * 1024;

    // Bot: Each pair is (cluster path, shape name).
    bool Publish(const TArray<TPair<FString, FString>>& Shapes, const TMap<FString, TArray<uint16>>& FieldEffectEntriesByLevel,
                 const TArray<int32>& SpellMagicIds, const TArray<int32>& BattleEffectKeys);

private:
    FFXSharedMemoryChannel Channel;
    uint32 Version = 0;
};
