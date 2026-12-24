# Bot: Generates /Game/Materials/M_FFXSceneOpaque, the material UFFXSceneMirrorQuad lays FFX's opaque scene into UE5's
# base pass with: FFX's colour through ffx_display_inverse_node, divided by eye adaptation so FFX's scene keeps FFX's
# brightness under any exposure, at FFX's depth by pixel depth offset. Where FFX drew nothing it is masked, or with
# ShowsClearColour shows FFX's clear colour behind everything of UE5's.
# Run headless against the project:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -AllowCommandletRendering
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import content_source
import ffx_display_inverse_node

FOLDER = "/Game/Materials"
NAME = "M_FFXSceneOpaque"

# Bot: Carries TSR's temporal jitter the way real geometry does. The plate's UV comes from the raster grid, which does
# not move with the jitter, so TSR would un-jitter samples that never moved and shift the mirrored image every frame.
SAMPLE_UV_CODE = """float2 Uv = GetViewportUV(Parameters);
return Uv - ResolvedView.TemporalAAJitter.xy * float2(0.5f, -0.5f);"""
# Bot: One texel, never a blend: between two surfaces a filtered depth is a distance neither of them is at.
DEPTH_CODE = """uint Width, Height;
MirrorDepth.GetDimensions(Width, Height);
return MirrorDepth.Load(int3(min(uint2(saturate(UV) * float2(Width, Height)), uint2(Width - 1, Height - 1)), 0)).r;"""
COVERAGE_CODE = "return D < 0.999999f ? 1.0f : ShowsClearColour;"
# Bot: The clear colour lies 10,000 km away, beyond any sky dome.
DISTANCE_CODE = "return D < 0.999999f ? Surface : 1e9f;"

lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# Bot: A headless editor hasn't scanned the folder yet, so an earlier run's asset would look absent.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)


def make_material():
    path = f"{FOLDER}/{NAME}"
    content_source.remove(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    for name, value in {"blend_mode": unreal.BlendMode.BLEND_MASKED, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT,
                        "two_sided": True, "use_material_attributes": True,
                        "pixel_depth_offset_mode": unreal.PixelDepthOffsetMode.PDOM_LEGACY}.items():
        material.set_editor_property(name, value)

    def node(kind, x, y, inputs=(), **properties):
        made = mel.create_material_expression(material, kind, x, y)
        for name, value in properties.items():
            made.set_editor_property(name, value)
        for source, output, pin in inputs:
            if not mel.connect_material_expressions(source, output, made, pin):
                raise RuntimeError(f"can't connect {source.get_name()}.{output} to {made.get_name()}.{pin}")
        return made

    def custom(description, code, output_type, x, y, inputs=()):
        pins = []
        for _, _, name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        made = node(unreal.MaterialExpressionCustom, x, y, description=description, code=code, output_type=output_type)
        made.set_editor_property("inputs", pins)
        for source, output, name in inputs:
            if not mel.connect_material_expressions(source, output, made, name):
                raise RuntimeError(f"can't connect {source.get_name()} to {description}")
        return made

    def scalar(name, default, group, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=default, group=group)

    uv = custom("FFXMirrorSampleUV", SAMPLE_UV_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT2, -2100, 500)
    colour = node(unreal.MaterialExpressionTextureSampleParameter2D, -1300, 0, [(uv, "", "UVs")], parameter_name="MirrorColour", group="Mirror")
    depth_texture = node(unreal.MaterialExpressionTextureObjectParameter, -2100, 700, parameter_name="MirrorDepth", group="Mirror",
                         texture=unreal.load_asset("/Engine/EngineMaterials/Good64x64TilingNoiseHighFreq"),
                         sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    depth = custom("FFXMirrorDepth", DEPTH_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1, -1820, 500,
                   [(uv, "", "UV"), (depth_texture, "", "MirrorDepth")])

    light = ffx_display_inverse_node.make_node(material, -1040, 0)
    if not mel.connect_material_expressions(colour, "RGB", light, "Colour"):
        raise RuntimeError("can't connect the FFX colour")
    exposure = node(unreal.MaterialExpressionMax, -1040, 162, [(node(unreal.MaterialExpressionEyeAdaptation, -1300, 176), "", "A"),
                                                              (node(unreal.MaterialExpressionConstant, -1300, 338, r=0.0001), "", "B")])
    unexposed = node(unreal.MaterialExpressionDivide, -780, 0, [(light, "", "A"), (exposure, "", "B")])
    emissive = node(unreal.MaterialExpressionMultiply, -520, 0, [(unexposed, "", "A"), (scalar("ColourScale", 1.0, "Colour", -780, 162), "", "B")])
    coverage = custom("FFXMirrorCoverage", COVERAGE_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1, -520, 162,
                      [(depth, "", "D"), (scalar("ShowsClearColour", 0.0, "Colour", -780, 243), "", "ShowsClearColour")])

    denominator = node(unreal.MaterialExpressionSubtract, -1560, 662, [(scalar("DepthMappingB", 0.0, "Depth", -1820, 676), "", "A"), (depth, "", "B")])
    distance = node(unreal.MaterialExpressionDivide, -1300, 500, [(scalar("DepthMappingA", 0.0, "Depth", -1560, 500), "", "A"), (denominator, "", "B")])
    ahead = node(unreal.MaterialExpressionMax, -1040, 324, [(distance, "", "A")], const_b=0.0)
    scaled = node(unreal.MaterialExpressionMultiply, -780, 324, [(ahead, "", "A"), (scalar("DistanceScale", 10.0, "Depth", -1040, 486), "", "B")])
    placed = custom("FFXMirrorDistance", DISTANCE_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1, -650, 324,
                    [(depth, "", "D"), (scaled, "", "Surface")])
    offset = node(unreal.MaterialExpressionSubtract, -520, 324, [(placed, "", "A"), (node(unreal.MaterialExpressionPixelDepth, -780, 486), "", "B")])

    attributes = node(unreal.MaterialExpressionMakeMaterialAttributes, -260, 0,
                      [(emissive, "", "EmissiveColor"), (coverage, "", "OpacityMask"), (offset, "", "PixelDepthOffset")])
    if not mel.connect_material_property(attributes, "", unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES):
        raise RuntimeError("can't connect the material attributes")

    mel.recompile_material(material)
    if not lib.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"can't save {path}")
    unreal.log(f"FFXMOD saved {path}")


make_material()
