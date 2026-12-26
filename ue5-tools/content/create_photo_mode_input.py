"""Bot: Builds the photo mode's Enhanced Input assets in /Game/FFXBridge/Input: its actions, and the mapping context with
their keys. The project's DefaultGame.ini names them under [/Script/FFXBridge.FFXPhotoModeInputSettings].
Assets already there are updated in place, so what references them keeps working.
"""
import unreal

FOLDER = "/Game/FFXBridge/Input"
AXIS_1D = unreal.InputActionValueType.AXIS1D
AXIS_2D = unreal.InputActionValueType.AXIS2D
BUTTON = unreal.InputActionValueType.BOOLEAN


def forward(context):
    return unreal.new_object(unreal.InputModifierSwizzleAxis, context)


def negated(context):
    return unreal.new_object(unreal.InputModifierNegate, context)


# Bot: UE5's viewport sends the right stick's Y negated, and no other axis (FSceneViewport::OnAnalogValueChanged).
def up_and_down_swapped(context):
    modifier = negated(context)
    modifier.set_editor_property("bX", False)
    modifier.set_editor_property("bZ", False)
    return modifier


def dead_zone(context):
    return unreal.new_object(unreal.InputModifierDeadZone, context)


# Bot: Each action's kind, and its keys with what changes their values. Prompts show the keys in this order.
ACTIONS = {
    "Move": (AXIS_2D, [("W", [forward]), ("A", [negated]), ("S", [forward, negated]), ("D", []), ("Gamepad_Left2D", [dead_zone])]),
    "Rise": (AXIS_1D, [("E", []), ("Q", [negated]), ("Gamepad_RightTriggerAxis", []), ("Gamepad_LeftTriggerAxis", [negated])]),
    "Look": (AXIS_2D, [("Mouse2D", [])]),
    "Turn": (AXIS_2D, [("Gamepad_Right2D", [dead_zone, up_and_down_swapped])]),
    "FieldOfView": (AXIS_1D, [("Left", [negated]), ("Right", []), ("Gamepad_DPad_Left", [negated]), ("Gamepad_DPad_Right", [])]),
    "Slow": (BUTTON, [("LeftShift", []), ("Gamepad_LeftShoulder", [])]),
    "Reset": (BUTTON, [("F", []), ("Gamepad_LeftThumbstick", [])]),
    "Screenshot": (BUTTON, [("X", []), ("Gamepad_Special_Right", [])]),
    "HidePrompts": (BUTTON, [("LeftControl", []), ("Gamepad_FaceButton_Top", [])]),
    "Leave": (BUTTON, [("Escape", []), ("Gamepad_Special_Left", [])]),
}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def load_or_create(name, asset_class, factory):
    path = f"{FOLDER}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    return asset_tools.create_asset(name, FOLDER, asset_class, factory)


def mapping(context, action, key_name, modifiers):
    key = unreal.Key()
    key.set_editor_property("key_name", key_name)
    result = unreal.EnhancedActionKeyMapping()
    result.set_editor_property("action", action)
    result.set_editor_property("key", key)
    result.set_editor_property("modifiers", [make(context) for make in modifiers])
    return result


context = load_or_create("IMC_FFXPhotoMode", unreal.InputMappingContext, unreal.InputMappingContext_Factory())
actions = []
mappings = []
for name, (value_type, keys) in ACTIONS.items():
    action = load_or_create(f"IA_FFXPhoto{name}", unreal.InputAction, unreal.InputAction_Factory())
    action.set_editor_property("value_type", value_type)
    action.set_editor_property("trigger_when_paused", True)
    action.set_editor_property("consume_input", False)
    # Bot: So opposite keys cancel out.
    action.set_editor_property("accumulation_behavior", unreal.InputActionAccumulationBehavior.CUMULATIVE)
    actions.append(action)
    mappings += [mapping(context, action, key_name, modifiers) for key_name, modifiers in keys]

key_mappings = unreal.InputMappingContextMappingData()
key_mappings.set_editor_property("mappings", mappings)
context.set_editor_property("default_key_mappings", key_mappings)

for asset in [*actions, context]:
    unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
unreal.log(f"create_photo_mode_input: built {FOLDER}")
