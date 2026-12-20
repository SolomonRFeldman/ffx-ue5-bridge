# Bot: Generates the material functions a stand-in's materials take FFX's battle look through, as UFFXBattleLookPublisher
# hands it over in Custom Primitive Data:
# - MF_FFXBattleState: FFX's values (model colour and alpha with the vertex colour sweep multiplied in, HSV offsets,
#   petrify's progress) and a per-frame dither.
# - MF_FFXBattleColour: a colour through FFX's HSV offsets (petrify greys it), then FFX's model colour (a death tints it
#   blue). It goes on each colour a material builds its surface from: a Slab's albedo and emissive, or a classic
#   material's base and emissive colour.
# - MF_FFXBattleLook: a finished Substrate material faded by FFX's alpha (Coverage Weight), and its opacity mask dithered
#   by it, for the material's Front Material and Opacity Mask.
# - MF_FFXBattleLookClassic: the same fade for a classic material's Opacity and Opacity Mask.
# Run headless against the project, with no editor holding the functions open:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -nullrhi
import unreal

FOLDER = "/Game/Materials"
STATE = "MF_FFXBattleState"
COLOUR = "MF_FFXBattleColour"
LOOK = "MF_FFXBattleLook"
LOOK_CLASSIC = "MF_FFXBattleLookClassic"
# Bot: UFFXBattleLookPublisher's Custom Primitive Data indices.
COLOUR_INDEX = 0
HSV_SCALE_INDEX = 4
VERTEX_COLOUR_ORIGIN_INDEX = 8
VERTEX_COLOUR_MODIFY_INDEX = 12
VERTEX_COLOUR_HEIGHT_INDEX = 16

# Bot: FFX's ChrLit vertex colour sweep (Threaten), per pixel where FFX tints per vertex: Origin at world height Height.x,
# blending to Modify at Height.x + Height.y, multiplied into the model colour.
SWEEP_CODE = """
float blend = saturate((WorldPosition.z - Height.x) / Height.y);
return Colour * lerp(Origin, Modify, blend);
"""

# Bot: FFX's ChrLit HSV step: saturation and value offsets in 1/256ths on the gamma-space colour, off while w < 0; hue
# (x) is unused. The colour is rebuilt around its own hue. Value isn't clamped at 1 so emissive keeps its range.
HSV_CODE = """
if (Hsv.w < 0) return Colour;
float3 gamma = pow(max(Colour, 0), 1.0 / 2.2);
float high = max(gamma.r, max(gamma.g, gamma.b));
float chroma = high - min(gamma.r, min(gamma.g, gamma.b));
float3 hue = chroma > 0 ? (gamma - (high - chroma)) / chroma : 0;
float saturation = saturate((high > 0 ? chroma / high : 0) + Hsv.y / 256);
float value = max(high + Hsv.z / 256, 0);
return pow(value * (1 - saturation * (1 - hue)), 2.2);
"""

# Bot: Petrify drives saturation to -256 (fully grey) in FFX's palette animation.
PETRIFIED_CODE = """
return Hsv.w < 0 ? 0 : saturate(-Hsv.y / 256);
"""

# Bot: Jorge Jimenez's interleaved gradient noise in [0, 1), a new pattern each frame; temporal AA blends what it gates
# into a fade.
DITHER_CODE = """
float2 pixel = Parameters.SvPosition.xy + 5.588238 * (View.StateFrameIndexMod8);
return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
"""

# Bot: Keeps a pixel with probability Alpha, as its own mask decides; dropped pixels fail any clip value.
MASK_CODE = """
return Dither < Alpha ? Mask : 0;
"""

assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary

unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([FOLDER], True)


def named_input(name):
    custom_input = unreal.CustomInput()
    custom_input.set_editor_property("input_name", name)
    return custom_input


PIN_NAMES = {unreal.MaterialExpressionFunctionInput: "input_name", unreal.MaterialExpressionFunctionOutput: "output_name"}

# Bot: Materials link to a function's pin by this id, so it must never change.
PIN_IDS = {
    (STATE, unreal.MaterialExpressionFunctionOutput, "Dither"): "03A795CE466BA11EE95DCB9E7246479A",
    (STATE, unreal.MaterialExpressionFunctionOutput, "Petrified"): "CA176D0547CA7DF80B144CBBCDC0ED95",
    (STATE, unreal.MaterialExpressionFunctionOutput, "HsvScale"): "73B4BD8B4CB36F8DAC57F688184683D9",
    (STATE, unreal.MaterialExpressionFunctionOutput, "Alpha"): "98CC242B44AA6741770952A44EAAEF4E",
    (STATE, unreal.MaterialExpressionFunctionOutput, "Colour"): "7A6FFB4B4D7A37B79A9A2BB2EED6F6E0",
    (COLOUR, unreal.MaterialExpressionFunctionOutput, "Colour"): "5809848D4D522184035DB2A83DA98B99",
    (COLOUR, unreal.MaterialExpressionFunctionInput, "Colour"): "3766736F4BD6DC0475E1C7A8B2E44AA3",
    (LOOK, unreal.MaterialExpressionFunctionOutput, "Opacity Mask"): "ADFCF8B04F23AE8B9A18F0AC3C5213B9",
    (LOOK, unreal.MaterialExpressionFunctionOutput, "Front Material"): "66B326F548CF252DBFED799FAAD74FA0",
    (LOOK, unreal.MaterialExpressionFunctionInput, "Opacity Mask"): "B05E991E41A28B1B6E595AB3EF7F9552",
    (LOOK, unreal.MaterialExpressionFunctionInput, "Front Material"): "23B6817749A72D11E997448121171083",
    (LOOK_CLASSIC, unreal.MaterialExpressionFunctionOutput, "Opacity Mask"): "F9630D1941AD08942469238F7C533F6C",
    (LOOK_CLASSIC, unreal.MaterialExpressionFunctionOutput, "Opacity"): "94616DCD430EF632E677E9B18F8B26F2",
    (LOOK_CLASSIC, unreal.MaterialExpressionFunctionInput, "Opacity Mask"): "314289A04C3FCEF9006A10B26A22C386",
    (LOOK_CLASSIC, unreal.MaterialExpressionFunctionInput, "Opacity"): "F16FC0244340F1ECE72A32B5AFA52C23",
}


class FunctionGraph:
    """A material function rebuilt from expressions wired by pin name. Its existing inputs and outputs are kept and
    rewired, as materials link to them by their ids: recreating a pin unlinks every material using it."""

    def __init__(self, name, description):
        self.name = name
        self.pins = {}
        path = "{}/{}".format(FOLDER, name)
        if assets.does_asset_exist(path):
            self.function = assets.load_asset(path)
            for expression in library.get_material_function_expressions(self.function):
                pin_name = PIN_NAMES.get(type(expression))
                if pin_name is None:
                    library.delete_material_expression_in_function(self.function, expression)
                else:
                    self.pins[(type(expression), str(expression.get_editor_property(pin_name)))] = expression
            # Bot: Deleting an expression can leave others behind.
            if len(library.get_material_function_expressions(self.function)) != len(self.pins):
                raise RuntimeError("{}: couldn't clear the old graph".format(name))
        else:
            self.function = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                name, FOLDER, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())
        self.function.set_editor_property("description", description)
        self.function.set_editor_property("expose_to_library", True)

    def add(self, expression_class, x, y, inputs=(), **properties):
        expression = library.create_material_expression_in_function(self.function, expression_class, x, y)
        for name, value in properties.items():
            expression.set_editor_property(name, value)
        for source, output, pin in inputs:
            self.connect(source, output, expression, pin)
        return expression

    def connect(self, source, output, target, pin):
        if not library.connect_material_expressions(source, output, target, pin):
            raise RuntimeError("{}: can't connect {}.{} to {}.{} (its pins: {})".format(
                self.name, source.get_name(), output, target.get_name(), pin, library.get_material_expression_input_names(target)))

    def pin(self, expression_class, name, x, y, inputs=(), **properties):
        expression = self.pins.pop((expression_class, name), None)
        if expression is None:
            expression = self.add(expression_class, x, y, inputs, **properties)
            if not unreal.FFXMaterialPinLibrary.set_pin_id(expression, PIN_IDS[(self.name, expression_class, name)]):
                raise RuntimeError("{}: can't set {}'s id".format(self.name, name))
            return expression
        properties.update(material_expression_editor_x=x, material_expression_editor_y=y)
        for property_name, value in properties.items():
            expression.set_editor_property(property_name, value)
        for source, output, input_pin in inputs:
            self.connect(source, output, expression, input_pin)
        return expression

    def function_input(self, name, input_type, default, priority, x, y):
        properties = dict(input_name=name, input_type=input_type, sort_priority=priority)
        if default is not None:
            preview = unreal.Vector4f()
            for axis, value in zip("xyzw", default):
                preview.set_editor_property(axis, value)
            properties.update(preview_value=preview, use_preview_value_as_default=True)
        return self.pin(unreal.MaterialExpressionFunctionInput, name, x, y, **properties)

    def function_output(self, name, source, output, priority, x, y):
        return self.pin(unreal.MaterialExpressionFunctionOutput, name, x, y, [(source, output, "")], output_name=name,
                        sort_priority=priority)

    def call(self, function_name, x, y, inputs=()):
        function = assets.load_asset("{}/{}".format(FOLDER, function_name))
        return self.add(unreal.MaterialExpressionMaterialFunctionCall, x, y, inputs, material_function=function)

    def primitive_vector(self, name, index, default, x, y):
        return self.add(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(*default),
                        use_custom_primitive_data=True, primitive_data_index=index)

    def custom(self, description, code, output_type, inputs, x, y):
        custom = self.add(unreal.MaterialExpressionCustom, x, y, description=description, code=code, output_type=output_type)
        custom.set_editor_property("inputs", [named_input(name) for name, _, _ in inputs])
        for name, source, output in inputs:
            self.connect(source, output, custom, name)
        return custom

    def save(self):
        for expression in self.pins.values():
            library.delete_material_expression_in_function(self.function, expression)
        library.update_material_function(self.function)
        if not assets.save_loaded_asset(self.function, only_if_is_dirty=False):
            raise RuntimeError("{}: save failed (is an editor holding it open?)".format(self.name))
        unreal.log("FFXBATTLELOOK saved {}".format(self.function.get_path_name()))


def build_state():
    graph = FunctionGraph(STATE, "FFX's battle state for this model (UFFXBattleLookPublisher): model colour and alpha "
                                 "(with FFX's vertex colour sweep), HSV offsets, petrify's progress, and a per-frame "
                                 "dither for fading masked surfaces.")
    material_colour = graph.primitive_vector("FFXBattleColour", COLOUR_INDEX, (1, 1, 1, 1), -1200, -300)
    origin = graph.primitive_vector("FFXBattleVertexColourOrigin", VERTEX_COLOUR_ORIGIN_INDEX, (1, 1, 1, 1), -1200, -100)
    modify = graph.primitive_vector("FFXBattleVertexColourModify", VERTEX_COLOUR_MODIFY_INDEX, (1, 1, 1, 1), -1200, 100)
    height = graph.primitive_vector("FFXBattleVertexColourHeight", VERTEX_COLOUR_HEIGHT_INDEX, (0, 1, 0, 0), -1200, 300)
    world_position = graph.add(unreal.MaterialExpressionWorldPosition, -1200, 500)
    colour = graph.custom("FFX vertex colour sweep", SWEEP_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT4,
                          [("Colour", material_colour, "RGBA"), ("Origin", origin, "RGBA"), ("Modify", modify, "RGBA"),
                           ("Height", height, "RGBA"), ("WorldPosition", world_position, "")], -800, 0)
    colour_rgb = graph.add(unreal.MaterialExpressionComponentMask, -300, 0, [(colour, "", "")], r=True, g=True, b=True, a=False)
    colour_alpha = graph.add(unreal.MaterialExpressionComponentMask, -300, 100, [(colour, "", "")], r=False, g=False, b=False, a=True)
    hsv_scale = graph.primitive_vector("FFXBattleHsvScale", HSV_SCALE_INDEX, (0, 0, 0, -1), -600, 300)
    petrified = graph.custom("FFX petrify amount", PETRIFIED_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1,
                             [("Hsv", hsv_scale, "RGBA")], -300, 400)
    dither = graph.custom("FFX dither", DITHER_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1, [], -300, 600)
    graph.function_output("Colour", colour_rgb, "", 0, 0, 0)
    graph.function_output("Alpha", colour_alpha, "", 1, 0, 100)
    graph.function_output("HsvScale", hsv_scale, "RGBA", 2, 0, 300)
    graph.function_output("Petrified", petrified, "", 3, 0, 400)
    graph.function_output("Dither", dither, "", 4, 0, 600)
    graph.save()


def build_colour():
    graph = FunctionGraph(COLOUR, "A surface colour in FFX's battle look: HSV offsets (petrify greys it), then the model "
                                  "colour (a death tints it). Goes on each colour the surface is built from.")
    colour_in = graph.function_input("Colour", unreal.FunctionInputType.FUNCTION_INPUT_VECTOR3, (1, 1, 1, 1), 0, -700, 0)
    state = graph.call(STATE, -700, 200)
    hsv = graph.custom("FFX HSV step", HSV_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                       [("Colour", colour_in, ""), ("Hsv", state, "HsvScale")], -400, 0)
    tinted = graph.add(unreal.MaterialExpressionMultiply, -150, 0, [(hsv, "", "A"), (state, "Colour", "B")])
    graph.function_output("Colour", tinted, "", 0, 100, 0)
    graph.save()


def build_look():
    graph = FunctionGraph(LOOK, "A finished Substrate material in FFX's battle look: faded by FFX's alpha (Coverage Weight), "
                                "its opacity mask dithered by it. Goes between the material and its Front Material and "
                                "Opacity Mask.")
    material_in = graph.function_input("Front Material", unreal.FunctionInputType.FUNCTION_INPUT_SUBSTRATE, None, 0, -700, 0)
    mask_in = graph.function_input("Opacity Mask", unreal.FunctionInputType.FUNCTION_INPUT_SCALAR, (1, 1, 1, 1), 1, -700, 300)
    state = graph.call(STATE, -700, 500)
    faded = graph.add(unreal.MaterialExpressionSubstrateWeight, -300, 0)
    graph.connect(material_in, "", faded, library.get_material_expression_input_names(faded)[0])
    graph.connect(state, "Alpha", faded, library.get_material_expression_input_names(faded)[1])
    mask = graph.custom("FFX mask fade", MASK_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1,
                        [("Mask", mask_in, ""), ("Alpha", state, "Alpha"), ("Dither", state, "Dither")], -300, 300)
    graph.function_output("Front Material", faded, "", 0, 100, 0)
    graph.function_output("Opacity Mask", mask, "", 1, 100, 300)
    graph.save()


def build_look_classic():
    graph = FunctionGraph(LOOK_CLASSIC, "A classic material's opacity in FFX's battle look: Opacity times FFX's alpha, Opacity "
                                        "Mask dithered by it.")
    opacity_in = graph.function_input("Opacity", unreal.FunctionInputType.FUNCTION_INPUT_SCALAR, (1, 1, 1, 1), 0, -700, 0)
    mask_in = graph.function_input("Opacity Mask", unreal.FunctionInputType.FUNCTION_INPUT_SCALAR, (1, 1, 1, 1), 1, -700, 300)
    state = graph.call(STATE, -700, 500)
    opacity = graph.add(unreal.MaterialExpressionMultiply, -300, 0, [(opacity_in, "", "A"), (state, "Alpha", "B")])
    mask = graph.custom("FFX mask fade", MASK_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1,
                        [("Mask", mask_in, ""), ("Alpha", state, "Alpha"), ("Dither", state, "Dither")], -300, 300)
    graph.function_output("Opacity", opacity, "", 0, 100, 0)
    graph.function_output("Opacity Mask", mask, "", 1, 100, 300)
    graph.save()


build_state()
build_colour()
build_look()
build_look_classic()
