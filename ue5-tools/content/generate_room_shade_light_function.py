# Bot: Generates /Game/Materials/LF_FFXRoomShade, the light function FFX Room Lights dims its key lights with where FFX
# paints shade on the room's walkmesh: the lit surface's spot looked up from above in the room's shade map (display
# values, 0.15 dark to 1 fully lit) and turned into UE5 linear light, as FFXDisplayLight.
# Run headless against the project:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -AllowCommandletRendering
import unreal

TARGET_DIR = "/Game/Materials"
TARGET_NAME = "LF_FFXRoomShade"
VECTORS = ("ShadeOrigin", "ShadeSize")

CODE = """const float2 UV = (WorldPosition.xy - ShadeOrigin.xy) / ShadeSize.xy;
const float Lit = Texture2DSample(Shade, ShadeSampler, UV).r;
return pow(Lit, 2.2f).xxx;"""

mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary

unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([TARGET_DIR], True)


def named_input(name):
    custom_input = unreal.CustomInput()
    custom_input.set_editor_property("input_name", name)
    return custom_input


def connect(source, output, target, target_input):
    if not mel.connect_material_expressions(source, output, target, target_input):
        raise RuntimeError("can't connect {} to {}".format(source.get_name(), target_input))


def build():
    path = "{}/{}".format(TARGET_DIR, TARGET_NAME)
    material = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        TARGET_NAME, TARGET_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)

    shade = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    shade.set_editor_property("description", "FFX Walkmesh Shade")
    shade.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    shade.set_editor_property("inputs", [named_input(name) for name in ("WorldPosition", "Shade") + VECTORS])
    shade.set_editor_property("code", CODE)

    position = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -700, -200)
    connect(position, "", shade, "WorldPosition")

    texture = mel.create_material_expression(material, unreal.MaterialExpressionTextureObjectParameter, -700, 0)
    texture.set_editor_property("parameter_name", "Shade")
    texture.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    connect(texture, "", shade, "Shade")

    for index, name in enumerate(VECTORS):
        vector = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, 200 + index * 150)
        vector.set_editor_property("parameter_name", name)
        vector.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 0.0) if name == "ShadeOrigin" else unreal.LinearColor(1.0, 1.0, 1.0, 0.0))
        connect(vector, "", shade, name)

    if not mel.connect_material_property(shade, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("can't connect the shade to emissive")
    mel.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("can't save {}".format(path))
    unreal.log("FFXMOD saved {}".format(path))


build()
