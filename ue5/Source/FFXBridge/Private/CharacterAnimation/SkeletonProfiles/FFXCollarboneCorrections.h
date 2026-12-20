#pragma once

#include "CoreMinimal.h"

// Bot: Degrees a character's replacement rests its collarbones forward of the retargeter's own rest pose, negative for back, by
// FFX model id. For the characters whose shoulders that pose misses; 0 for any other.
namespace FFXCollarboneCorrections
{
    double Find(uint16 ModelId);
}
