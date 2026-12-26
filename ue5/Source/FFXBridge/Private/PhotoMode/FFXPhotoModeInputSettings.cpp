#include "PhotoMode/FFXPhotoModeInputSettings.h"

#include "InputAction.h"

const UInputAction* UFFXPhotoModeInputSettings::Load(const TSoftObjectPtr<UInputAction>& Action) const
{
    const UInputAction* Loaded = Action.LoadSynchronous();
    if (!Loaded) UE_LOG(LogTemp, Error, TEXT("FFXBridge: the photo mode has no action '%s': set it under Project Settings > FFX Photo Mode Input."), *Action.ToString());
    return Loaded;
}
