# Bot: Generates /Game/Materials/M_FFXRealizedWeapon, the material AFFXRealizedWeapon shows FFX's own weapons with:
# FFX's base texture with its six CHR_TEXTURE_ANIMATION patches stamped on top (PatchnTexture / PatchnRect /
# PatchnWeight), tinted by MaterialColour's hue, lit by the room's lights, discarding below AlphaThreshold as FFX does.
# Run headless against the project:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -AllowCommandletRendering
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import content_source

FOLDER = "/Game/Materials"
NAME = "M_FFXRealizedWeapon"
PATCHES = 6

lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# Bot: A headless editor hasn't scanned the folder yet, so an earlier run's asset would look absent.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)


def named_input(name):
    custom_input = unreal.CustomInput()
    custom_input.set_editor_property("input_name", name)
    return custom_input


def mask(material, channels, x, y):
    expression = mel.create_material_expression(material, unreal.MaterialExpressionComponentMask, x, y)
    for channel in "rgba":
        expression.set_editor_property(channel, channel in channels)
    return expression


def make_material():
    path = "{}/{}".format(FOLDER, NAME)
    content_source.remove(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("used_with_skeletal_mesh", True)
    material.set_editor_property("opacity_mask_clip_value", 0.5)

    uv = mel.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -1200, -400)
    base = mel.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -1200, -250)
    base.set_editor_property("parameter_name", "FFXTexture")

    stamps = []
    inputs = [named_input("UV"), named_input("Base")]
    for n in range(1, PATCHES + 1):
        inputs += [named_input("P{}Tex".format(n)), named_input("P{}Rect".format(n)), named_input("P{}Weight".format(n))]
        stamps.append(
            "if (P{0}Weight > 0) {{ float2 Size; P{0}Tex.GetDimensions(Size.x, Size.y);"
            " const float2 Local = (UV - P{0}Rect.xy) / P{0}Rect.zw;"
            " const float4 Patch = Texture2DSample(P{0}Tex, P{0}TexSampler, clamp(Local, 0.5f / Size, 1.0f - 0.5f / Size));"
            " if (all(Local == saturate(Local))) Result = lerp(Result, Patch, P{0}Weight); }}".format(n))

    patches = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -500, 0)
    patches.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    patches.set_editor_property("description", "FFX texture patches")
    patches.set_editor_property("inputs", inputs)
    patches.set_editor_property("code", "float4 Result = Base;\n" + "\n".join(stamps) + "\nreturn Result;")
    mel.connect_material_expressions(uv, "", patches, "UV")
    mel.connect_material_expressions(base, "RGBA", patches, "Base")

    default_texture = unreal.load_asset("/Engine/EngineResources/DefaultTexture")
    for n in range(1, PATCHES + 1):
        y = -250 + n * 220
        texture = mel.create_material_expression(material, unreal.MaterialExpressionTextureObjectParameter, -1200, y)
        texture.set_editor_property("parameter_name", "Patch{}Texture".format(n))
        texture.set_editor_property("texture", default_texture)
        rect = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -950, y)
        rect.set_editor_property("parameter_name", "Patch{}Rect".format(n))
        rect.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
        weight = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -950, y + 120)
        weight.set_editor_property("parameter_name", "Patch{}Weight".format(n))
        weight.set_editor_property("default_value", 0.0)
        mel.connect_material_expressions(texture, "", patches, "P{}Tex".format(n))
        mel.connect_material_expressions(rect, "RGBA", patches, "P{}Rect".format(n))
        mel.connect_material_expressions(weight, "", patches, "P{}Weight".format(n))

    material_colour = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -500, 300)
    material_colour.set_editor_property("parameter_name", "MaterialColour")
    material_colour.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))

    colour = mask(material, "rgb", -300, -50)
    alpha = mask(material, "a", -300, 100)
    tint = mask(material, "rgb", -300, 300)
    mel.connect_material_expressions(patches, "", colour, "")
    mel.connect_material_expressions(patches, "", alpha, "")
    mel.connect_material_expressions(material_colour, "RGBA", tint, "")

    # Bot: FFX's MaterialColour carries how lit the spot is, which is lighting (on the field, the room's lights give it
    # from the walkmesh shade), so the weapon keeps only its hue: the colour over its brightest channel.
    red = mask(material, "r", -300, 400)
    green = mask(material, "g", -300, 470)
    blue = mask(material, "b", -300, 540)
    for channel in (red, green, blue):
        mel.connect_material_expressions(material_colour, "RGBA", channel, "")
    red_green = mel.create_material_expression(material, unreal.MaterialExpressionMax, -200, 430)
    mel.connect_material_expressions(red, "", red_green, "A")
    mel.connect_material_expressions(green, "", red_green, "B")
    brightest = mel.create_material_expression(material, unreal.MaterialExpressionMax, -150, 480)
    mel.connect_material_expressions(red_green, "", brightest, "A")
    mel.connect_material_expressions(blue, "", brightest, "B")
    above_zero = mel.create_material_expression(material, unreal.MaterialExpressionMax, -125, 530)
    above_zero.set_editor_property("const_b", 0.0001)
    mel.connect_material_expressions(brightest, "", above_zero, "A")
    hue = mel.create_material_expression(material, unreal.MaterialExpressionDivide, -100, 300)
    mel.connect_material_expressions(tint, "", hue, "A")
    mel.connect_material_expressions(above_zero, "", hue, "B")

    albedo = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, 0)
    mel.connect_material_expressions(colour, "", albedo, "A")
    mel.connect_material_expressions(hue, "", albedo, "B")
    mel.connect_material_property(albedo, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # Bot: FFX's character shader has no highlights.
    no_specular = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -100, 650)
    mel.connect_material_property(no_specular, "", unreal.MaterialProperty.MP_SPECULAR)

    # Bot: Clips where alpha - AlphaThreshold < 0, FFX's own discard test, against the 0.5 clip value.
    threshold = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -500, 500)
    threshold.set_editor_property("parameter_name", "AlphaThreshold")
    threshold.set_editor_property("default_value", 0.0)
    above = mel.create_material_expression(material, unreal.MaterialExpressionSubtract, -100, 200)
    mel.connect_material_expressions(alpha, "", above, "A")
    mel.connect_material_expressions(threshold, "", above, "B")
    centred = mel.create_material_expression(material, unreal.MaterialExpressionAdd, 50, 200)
    centred.set_editor_property("const_b", 0.5)
    mel.connect_material_expressions(above, "", centred, "A")
    mel.connect_material_property(centred, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    mel.recompile_material(material)
    return material


material = make_material()
unreal.log("FFXMOD saved {} = {}".format(material.get_path_name(), lib.save_loaded_asset(material, only_if_is_dirty=False)))
