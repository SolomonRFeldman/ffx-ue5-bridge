#pragma once

#include "NativeGameplayTags.h"

// Bot: The menu's UI actions; their keys are set under Project Settings > UI Input.
// Bot: Start: pauses and resumes. Bind it to Gamepad_Special_Right and Z, the keys FFXInputForwarder withholds from FFX as Start.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UI_ACTION_PAUSE);
// Bot: Triangle: applies the menu's changes.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UI_ACTION_APPLY);
// Bot: Cross: steps the focused choice forward. Bind it to Gamepad_FaceButton_Bottom, Enter and E, FFX's Cross keys.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UI_ACTION_SELECT);
