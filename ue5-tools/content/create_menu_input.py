"""Bot: Builds the menus' Enhanced Input assets in /Game/FFXBridge/Input, on the pad buttons' keys in the game's default
keyboard layout (the mod's FfxKeyBindings): Pause, Apply, Next and Previous Tab, CommonUI's Click (Cross) and Back
(Circle), their mapping context, and the CommonUI input data naming Click and Back.
Assets already there are updated in place, so what references them keeps working.

The project's DefaultGame.ini names them:
[/Script/CommonInput.CommonInputSettings]
InputData=/Game/FFXBridge/Input/B_FFXInputData.B_FFXInputData_C
bEnableEnhancedInputSupport=True
[/Script/FFXBridge.FFXMenuInputSettings]
MappingContext=/Game/FFXBridge/Input/IMC_FFXMenu.IMC_FFXMenu
PauseAction=/Game/FFXBridge/Input/IA_FFXPause.IA_FFXPause
ApplyAction=/Game/FFXBridge/Input/IA_FFXApply.IA_FFXApply
NextTabAction=/Game/FFXBridge/Input/IA_FFXNextTab.IA_FFXNextTab
PreviousTabAction=/Game/FFXBridge/Input/IA_FFXPreviousTab.IA_FFXPreviousTab

Run headless:
UnrealEditor-Cmd.exe FinalFantasyX.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
"""
import unreal

FOLDER = "/Game/FFXBridge/Input"

ACTION_KEYS = {
    "IA_FFXPause": ["Gamepad_Special_Right", "Z"],
    "IA_FFXApply": ["Gamepad_FaceButton_Top", "SpaceBar", "I"],
    "IA_FFXNextTab": ["Gamepad_RightShoulder", "T"],
    "IA_FFXPreviousTab": ["Gamepad_LeftShoulder", "Q"],
    "IA_FFXClick": ["Gamepad_FaceButton_Bottom", "Enter", "E"],
    "IA_FFXBack": ["Gamepad_FaceButton_Right", "BackSpace", "B"],
}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def load_or_create(name, asset_class, factory):
    path = f"{FOLDER}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    return asset_tools.create_asset(name, FOLDER, asset_class, factory)


def key(name):
    result = unreal.Key()
    result.set_editor_property("key_name", name)
    return result


actions = {}
for name in ACTION_KEYS:
    action = load_or_create(name, unreal.InputAction, unreal.InputAction_Factory())
    # Bot: CommonUI reads these keys itself; consuming them would starve the game's own mappings on the same keys.
    action.set_editor_property("consume_input", False)
    actions[name] = action

context = load_or_create("IMC_FFXMenu", unreal.InputMappingContext, unreal.InputMappingContext_Factory())
context.unmap_all()
for name, keys in ACTION_KEYS.items():
    for each in keys:
        context.map_key(actions[name], key(each))

input_data_path = f"{FOLDER}/B_FFXInputData"
if unreal.EditorAssetLibrary.does_asset_exist(input_data_path):
    input_data = unreal.load_asset(input_data_path)
else:
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.CommonUIInputData)
    input_data = asset_tools.create_asset("B_FFXInputData", FOLDER, unreal.Blueprint, factory)
unreal.BlueprintEditorLibrary.compile_blueprint(input_data)
defaults = unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(input_data))
defaults.set_editor_property("enhanced_input_click_action", actions["IA_FFXClick"])
defaults.set_editor_property("enhanced_input_back_action", actions["IA_FFXBack"])

for asset in [*actions.values(), context, input_data]:
    unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
unreal.log(f"create_menu_input: built {FOLDER}")
