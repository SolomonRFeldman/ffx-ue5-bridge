# Bot: Generates /Game/Materials/M_FFXSceneTransparent, the material UFFXSceneTransparentQuad lays FFX's blended draws
# and refraction water over UE5's own surfaces with: translucent, unlit, premultiplied (alpha composite). It shows them
# only where UE5 shows its own surface between them and FFX's opaque one (M_FFXSceneOpaque already holds them as FFX
# drew them everywhere else), and turns FFX's display-ready colours back into the light UE5's post processing shows as
# them at exposure EV 0, divided by eye adaptation as M_FFXSceneOpaque is, so they keep FFX's brightness under any
# exposure. Run headless against the project:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -AllowCommandletRendering
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import content_source
import ffx_display_inverse_node

FOLDER = "/Game/Materials"
NAME = "M_FFXSceneTransparent"

TEXTURES = ("PlateColour", "PlateDepth", "LayerColour", "LayerDepth", "WaterOverBlack", "WaterOverWhite")
SCALARS = ("DepthMappingA", "DepthMappingB", "DistanceScale", "ShowsClearColour")

lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# Bot: A headless editor hasn't scanned the folder yet, so an earlier run's asset would look absent.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)

# Bot: M_FFXSceneOpaque's: the plate's UV carries TSR's jitter, so both quads read the same FFX texel for a pixel.
SAMPLE_UV = """float2 Uv = GetViewportUV(Parameters);
return Uv - ResolvedView.TemporalAAJitter.xy * float2(0.5f, -0.5f);"""

# Bot: The layer's textures hold FFX's 8-bit values behind sRGB views; FFX blends them as they are, so they're
# re-encoded to composite, and the result decoded back for the inverse. Returns the colour unpremultiplied, and its
# coverage; no coverage where FFX's opaque surface shows (the mirror holds the layer there) or UE5's lies in front.
LAYER = """struct FFFXLayer
{
    float3 Encode(float3 C)
    {
        C = saturate(C);
        return lerp(1.055f * pow(C, 1.0f / 2.4f) - 0.055f, C * 12.92f, step(C, 0.0031308f));
    }
    float3 Decode(float3 C)
    {
        C = saturate(C);
        return lerp(pow((C + 0.055f) / 1.055f, 2.4f), C / 12.92f, step(C, 0.04045f));
    }
    // Bot: FFX's depth as UE5's view distance, as M_FFXSceneOpaque's Pixel Depth Offset places it; 0 where FFX drew nothing.
    float Distance(float Depth, float A, float B, float Scale)
    {
        return Depth >= 0.999999f ? 0.0f : max(A / (B - Depth), 0.0f) * Scale;
    }
};
FFFXLayer Ffx;

uint Width, Height;
PlateDepth.GetDimensions(Width, Height);
const int3 Texel = int3(min(uint2(saturate(UV) * float2(Width, Height)), uint2(Width - 1, Height - 1)), 0);

const float4 Layer = float4(Ffx.Encode(LayerColour.Load(Texel).rgb), LayerColour.Load(Texel).a);
const float4 Black = float4(Ffx.Encode(WaterOverBlack.Load(Texel).rgb), WaterOverBlack.Load(Texel).a);
const bool bWater = Black.a > 0.0f;
if (!bWater && Layer.a <= 0.0f && all(Layer.rgb <= 0.0f)) return 0.0f;

const float Tolerance = 0.001f;
// Bot: The texel M_FFXSceneOpaque loads, so this is the very distance the plate's Pixel Depth Offset wrote.
const float PlateDistance = Ffx.Distance(PlateDepth.Load(Texel).r, DepthMappingA, DepthMappingB, DistanceScale);
const float SurfaceDistance = Ffx.Distance(LayerDepth.Load(Texel).r, DepthMappingA, DepthMappingB, DistanceScale);
const bool bShowsPlate = PlateDistance > 0.0f && abs(SceneDistance - PlateDistance) <= Tolerance * PlateDistance;
// Bot: Where FFX's opaque scene has nothing, the plate's picture lies 10,000 km away, this layer already in it.
const bool bShowsClearColour = ShowsClearColour > 0.0f && PlateDistance <= 0.0f && SceneDistance > 5e7f;
if (bShowsPlate || bShowsClearColour || (SurfaceDistance > 0.0f && SceneDistance < SurfaceDistance * (1.0f - Tolerance))) return 0.0f;

// Bot: A painted room is blended throughout, so this is its whole picture: filtered, for the upscaler's jitter to resolve.
// Something fading with nothing of FFX's behind it isn't: the mod marks it with no alpha here.
const bool bFading = WaterOverWhite.Load(Texel).a <= 0.0f;
if (SurfaceDistance > 0.0f && PlateDistance <= 0.0f && !bFading) return float4(Texture2DSample(PlateColour, PlateColourSampler, UV).rgb, 1.0f);

const float3 WaterColour = bWater ? Black.rgb : 0.0f;
const float Transmittance = bWater ? saturate(dot(Ffx.Encode(WaterOverWhite.Load(Texel).rgb) - Black.rgb, 1.0f / 3.0f)) : 1.0f;
const float4 Surface = float4(WaterColour + Layer.rgb * Transmittance, 1.0f - (1.0f - Layer.a) * Transmittance);
if (Surface.a <= 0.0f) return 0.0f;
return float4(Ffx.Decode(Surface.rgb / Surface.a), Surface.a);"""


def named_input(name):
    custom_input = unreal.CustomInput()
    custom_input.set_editor_property("input_name", name)
    return custom_input


def custom(material, description, code, inputs, output_type, x, y):
    expression = mel.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    expression.set_editor_property("description", description)
    expression.set_editor_property("output_type", output_type)
    expression.set_editor_property("inputs", [named_input(name) for name in inputs])
    expression.set_editor_property("code", code)
    return expression


def mask(material, channels, x, y):
    expression = mel.create_material_expression(material, unreal.MaterialExpressionComponentMask, x, y)
    for channel in "rgba":
        expression.set_editor_property(channel, channel in channels)
    return expression


def connect(source, source_output, target, target_input):
    if not mel.connect_material_expressions(source, source_output, target, target_input):
        raise RuntimeError("{}: can't connect {} to {}".format(NAME, source_output or source.get_name(), target_input))


def make_material():
    path = "{}/{}".format(FOLDER, NAME)
    content_source.remove(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("disable_depth_test", True)
    # Bot: The project draws translucency after DOF at half resolution; before DOF it keeps the scene's.
    material.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)

    sample_uv = custom(material, "FFX Sample UV", SAMPLE_UV, (), unreal.CustomMaterialOutputType.CMOT_FLOAT2, -1400, -400)
    layer = custom(material, "FFX Transparent Layer", LAYER, ("UV", "SceneDistance") + TEXTURES + SCALARS,
                   unreal.CustomMaterialOutputType.CMOT_FLOAT4, -700, 0)
    connect(sample_uv, "", layer, "UV")

    scene_depth = mel.create_material_expression(material, unreal.MaterialExpressionSceneDepth, -1400, -250)
    connect(scene_depth, "", layer, "SceneDistance")

    default_texture = unreal.load_asset("/Engine/EngineResources/Black")
    for index, name in enumerate(TEXTURES):
        texture = mel.create_material_expression(material, unreal.MaterialExpressionTextureObjectParameter, -1400, -100 + index * 150)
        texture.set_editor_property("parameter_name", name)
        texture.set_editor_property("texture", default_texture)
        connect(texture, "", layer, name)
    for index, name in enumerate(SCALARS):
        scalar = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -1100, 800 + index * 100)
        scalar.set_editor_property("parameter_name", name)
        connect(scalar, "", layer, name)

    colour = mask(material, "rgb", -400, -100)
    coverage = mask(material, "a", -400, 200)
    connect(layer, "", colour, "")
    connect(layer, "", coverage, "")

    inverse = ffx_display_inverse_node.make_node(material, -200, -100)
    connect(colour, "", inverse, "Colour")

    premultiplied = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, 400, -100)
    eye_adaptation = mel.create_material_expression(material, unreal.MaterialExpressionEyeAdaptation, -200, 100)
    floor = mel.create_material_expression(material, unreal.MaterialExpressionMax, 0, 100)
    floor.set_editor_property("const_b", 1e-4)
    connect(eye_adaptation, "", floor, "A")
    unexposed = mel.create_material_expression(material, unreal.MaterialExpressionDivide, 200, -100)
    connect(inverse, "", unexposed, "A")
    connect(floor, "", unexposed, "B")
    connect(unexposed, "", premultiplied, "A")
    connect(coverage, "", premultiplied, "B")

    mel.connect_material_property(premultiplied, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(coverage, "", unreal.MaterialProperty.MP_OPACITY)

    mel.recompile_material(material)
    if not lib.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("can't save {}".format(path))
    unreal.log("FFXMOD saved {}".format(path))


make_material()
