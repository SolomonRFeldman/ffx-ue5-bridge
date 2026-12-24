"""Bot: Builds the menus' Enhanced Input assets in /Game/FFXBridge/Input, Pause, Apply, Revert, Reset, Next and Previous
Tab, and CommonUI's Click and Back, the mapping context with the first four's keys, and the CommonUI input data naming
Click and Back.
The other actions' keys follow FFX's bindings as the game runs (UFFXMenuKeys).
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
RevertAction=/Game/FFXBridge/Input/IA_FFXRevert.IA_FFXRevert
ResetAction=/Game/FFXBridge/Input/IA_FFXReset.IA_FFXReset

Run headless:
UnrealEditor-Cmd.exe FFXUE5Bridge.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
"""
import unreal

FOLDER = "/Game/FFXBridge/Input"

ACTIONS = ["IA_FFXPause", "IA_FFXApply", "IA_FFXRevert", "IA_FFXReset", "IA_FFXNextTab", "IA_FFXPreviousTab", "IA_FFXClick", "IA_FFXBack"]
# Bot: Cross applies too, through Click, as on a key binding it rebinds instead.
FIXED_KEYS = {
    "IA_FFXPause": ["Gamepad_Special_Right", "Escape"],
    "IA_FFXApply": ["F"],
    "IA_FFXRevert": ["X", "Gamepad_FaceButton_Left"],
    "IA_FFXReset": ["R", "Gamepad_FaceButton_Top"],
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
for name in ACTIONS:
    action = load_or_create(name, unreal.InputAction, unreal.InputAction_Factory())
    # Bot: CommonUI reads these keys itself; consuming them would starve the game's own mappings on the same keys.
    action.set_editor_property("consume_input", False)
    actions[name] = action

context = load_or_create("IMC_FFXMenu", unreal.InputMappingContext, unreal.InputMappingContext_Factory())
context.unmap_all()
for name, keys in FIXED_KEYS.items():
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
