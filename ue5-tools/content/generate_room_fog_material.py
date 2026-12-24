# Bot: Generates /Game/Materials/PP_FFXRoomFog, the post process FFX Room Lights blends FFX's character fog onto UE5's
# own pixels with, to match the fog on FFX's characters: toward a tone-curved fog colour by view depth, in display
# colour. FFX's mirrored scene is unlit and carries FFX's fog already, so unlit pixels are left alone. It runs before depth
# of field, ahead of FFX's transparent layer and the compositor's HUD, menus and fades, so those are never fogged.
# Run headless against the project:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -AllowCommandletRendering
import unreal

TARGET_DIR = "/Game/Materials"
TARGET_NAME = "PP_FFXRoomFog"
SCALARS = ("FogNear", "FogFar", "FogCurve", "FogLimit")
INPUTS = ("Colour", "Depth", "ShadingModel", "Exposure", "FogColour") + SCALARS

# Bot: Matches the fog FFX's characters get: the fog colour through a three-segment brightness curve, then a fog over
# FFX units of view depth (UE5 centimetres / 10), applied to the colour as it will be shown (exposed, then display gamma, as FFXDisplayLight) and turned back into scene light.
CODE = """if (ShadingModel.r < 0.5f) return Colour.rgb;
const float Depth_FFX = Depth.r / 10.0f;
float Amount = saturate((Depth_FFX - FogNear) / (FogFar - FogNear + 0.01f));
Amount = min(pow(Amount, FogCurve), FogLimit);
const float3 Target = -0.038f + 0.84f * saturate(FogColour.rgb / 0.4f) + 0.1944f * saturate((FogColour.rgb - 0.4f) / 0.18f);
const float3 Shown = pow(max(Colour.rgb * Exposure, 0.0f), 1.0f / 2.2f);
const float3 Fogged = max(Shown + (Target - Shown) * Amount, 0.0f);
return pow(Fogged, 2.2f) / max(Exposure, 0.0001f);"""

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


def scene_texture(material, texture_id, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionSceneTexture, -700, y)
    node.set_editor_property("scene_texture_id", texture_id)
    return node


def build():
    path = "{}/{}".format(TARGET_DIR, TARGET_NAME)
    material = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        TARGET_NAME, TARGET_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    material.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)

    fog = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    fog.set_editor_property("description", "FFX Character Fog")
    fog.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    fog.set_editor_property("inputs", [named_input(name) for name in INPUTS])
    fog.set_editor_property("code", CODE)

    connect(scene_texture(material, unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, 0), "Color", fog, "Colour")
    connect(scene_texture(material, unreal.SceneTextureId.PPI_SCENE_DEPTH, 150), "Color", fog, "Depth")
    connect(scene_texture(material, unreal.SceneTextureId.PPI_SHADING_MODEL_ID, 300), "Color", fog, "ShadingModel")
    exposure = mel.create_material_expression(material, unreal.MaterialExpressionEyeAdaptation, -700, 375)
    connect(exposure, "", fog, "Exposure")

    colour = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, 450)
    colour.set_editor_property("parameter_name", "FogColour")
    connect(colour, "", fog, "FogColour")
    for index, name in enumerate(SCALARS):
        scalar = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -700, 600 + index * 100)
        scalar.set_editor_property("parameter_name", name)
        scalar.set_editor_property("default_value", 1.0 if name in ("FogFar", "FogCurve") else 0.0)
        connect(scalar, "", fog, name)

    if not mel.connect_material_property(fog, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("can't connect the fog to emissive")
    mel.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("can't save {}".format(path))
    unreal.log("FFXMOD saved {}".format(path))


build()
