# Bot: Generates the two materials UFFXRealizedMeshComponent chooses between for a part no material was picked for:
# - M_FFXRealizedSolid: masked. A pixel is solid where FFX doesn't blend its part or its alpha is at least SolidAlpha;
#   the rest is FFX's alpha as dithered coverage.
# - M_FFXRealizedSeeThrough: translucent at FFX's alpha, opaque where FFX doesn't blend.
# Both are M_FFXRealizedWeapon's texture, patches and discard in FFX's battle look, so that material and the battle look
# functions must be generated first. Run headless against the project:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -AllowCommandletRendering
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import content_source

FOLDER = "/Game/Materials"
BASE = "M_FFXRealizedWeapon"

SOLID_CODE = """
if (Alpha < Threshold) return 0;
if (Alpha >= 0.02 && Dither < Petrified) return 1;
return Blends < 0.5 || Alpha >= SolidAlpha ? 1 : Alpha;
"""
SEE_THROUGH_CODE = """
if (Alpha < Threshold) return 0;
if (Alpha >= 0.02 && Dither < Petrified) return 1;
return Blends < 0.5 ? 1 : Alpha;
"""

assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)


class RealizedMaterial:
    def __init__(self, name):
        self.name = name
        path = "{}/{}".format(FOLDER, name)
        content_source.remove(path)
        self.material = assets.duplicate_asset("{}/{}".format(FOLDER, BASE), path)
        if not self.material:
            raise RuntimeError("{}: can't duplicate {}".format(name, BASE))

    def add(self, expression_class, y, **properties):
        node = library.create_material_expression(self.material, expression_class, -250, y)
        for key, value in properties.items():
            node.set_editor_property(key, value)
        return node

    def scalar(self, name, default, y):
        return self.add(unreal.MaterialExpressionScalarParameter, y, parameter_name=name, default_value=default)

    def function(self, name, y):
        function = assets.load_asset("{}/{}".format(FOLDER, name))
        if not function:
            raise RuntimeError("{}: {} isn't generated".format(self.name, name))
        return self.add(unreal.MaterialExpressionMaterialFunctionCall, y, material_function=function)

    def connect(self, source, output, target, pin):
        if not library.connect_material_expressions(source, output, target, pin):
            raise RuntimeError("{}: can't connect {} to {}".format(self.name, output, pin))

    def connect_property(self, source, output, material_property):
        if not library.connect_material_property(source, output, material_property):
            raise RuntimeError("{}: can't connect {} to {}".format(self.name, output, material_property))

    def inputs_of(self, node):
        return library.get_inputs_for_material_expression(self.material, node)

    def generate(self, code, scalars, look_pin, target):
        """code decides the coverage from FFX's alpha; look_pin is MF_FFXBattleLookClassic's pin for it."""
        clipped = library.get_material_property_input_node(self.material, unreal.MaterialProperty.MP_OPACITY_MASK)
        alpha, threshold = self.inputs_of(self.inputs_of(clipped)[0])[:2]

        # Bot: MF_FFXBattleColour carries MaterialColour's tint, so it takes the place of the base material's own.
        tinted = library.get_material_property_input_node(self.material, unreal.MaterialProperty.MP_BASE_COLOR)
        battle_colour = self.function("MF_FFXBattleColour", 0)
        self.connect(self.inputs_of(tinted)[0], "", battle_colour, "Colour")
        self.connect_property(battle_colour, "Colour", unreal.MaterialProperty.MP_BASE_COLOR)

        state = self.function("MF_FFXBattleState", 1250)
        inputs = {"Alpha": (alpha, ""), "Threshold": (threshold, ""), "Petrified": (state, "Petrified"), "Dither": (state, "Dither")}
        for index, (name, default) in enumerate(scalars.items()):
            inputs[name] = (self.scalar(name, default, 750 + 100 * index), "")

        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        coverage = self.add(unreal.MaterialExpressionCustom, 400, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, code=code,
                            description="FFX coverage", inputs=pins)
        for name, (node, output) in inputs.items():
            self.connect(node, output, coverage, name)

        look = self.function("MF_FFXBattleLookClassic", 500)
        self.connect(coverage, "", look, look_pin)
        self.connect_property(look, look_pin, target)

        library.recompile_material(self.material)
        if not assets.save_loaded_asset(self.material, only_if_is_dirty=False):
            raise RuntimeError("{}: can't save".format(self.name))
        unreal.log("FFXMOD saved {}".format(self.material.get_path_name()))


solid = RealizedMaterial("M_FFXRealizedSolid")
# Bot: UE5 draws a mask value as that much blue-noise coverage when the clip value is 0.5.
solid.material.set_editor_property("dither_opacity_mask", True)
solid.material.set_editor_property("opacity_mask_clip_value", 0.5)
solid.generate(SOLID_CODE, {"Blends": 0.0, "SolidAlpha": 0.9}, "Opacity Mask", unreal.MaterialProperty.MP_OPACITY_MASK)

see_through = RealizedMaterial("M_FFXRealizedSeeThrough")
see_through.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
see_through.material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
see_through.material.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
see_through.generate(SEE_THROUGH_CODE, {"Blends": 0.0}, "Opacity", unreal.MaterialProperty.MP_OPACITY)
