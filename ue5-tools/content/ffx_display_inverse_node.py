# Bot: The material side of FFXDisplayInverse, shared by the FFX scene materials: a Custom node turning FFX's colour, as
# the display shows it, into the scene light UE5's post processing shows as that colour, before exposure. It looks the
# colour up in the display inverse the plugin builds from the view's grading and tone curve, and divides out the
# vignette and scene colour tint the tonemapper multiplies in per pixel. The quads set its parameters each frame.
import unreal

DESCRIPTION = "FFX Display Inverse"
TEXTURE = "DisplayInverse"
SCALARS = ("VignetteIntensity",)
VECTORS = ("VignetteCentre", "VignetteColour", "SceneColourTint")
INPUTS = ("Colour", TEXTURE) + SCALARS + VECTORS

# Bot: The display inverse holds UE5's LUT encoding of scene colour (LinToLog of colour + LogToLin(0)), indexed by the
# sRGB-encoded display colour on texel centres. The vignette is the tonemapper's cosine fourth law one.
CODE = """float3 Shown = saturate(Colour);
Shown = lerp(1.055f * pow(Shown, 1.0f / 2.4f) - 0.055f, Shown * 12.92f, step(Shown, 0.0031308f));

uint Width, Height, Depth;
DisplayInverse.GetDimensions(Width, Height, Depth);
const float3 Uvw = Shown * ((Width - 1.0f) / Width) + 0.5f / Width;
const float3 Encoded = Texture3DSampleLevel(DisplayInverse, DisplayInverseSampler, Uvw, 0).rgb;
const float3 Light = (exp2((Encoded - 444.0f / 1023.0f) * 14.0f) - exp2(-444.0f / 1023.0f * 14.0f)) * 0.18f;

const float Aspect = ResolvedView.ViewSizeAndInvSize.y * ResolvedView.ViewSizeAndInvSize.z;
float2 Lens = (GetViewportUV(Parameters) * 2.0f - 1.0f) * float2(1.0f, -Aspect) * (sqrt(2.0f) / sqrt(1.0f + Aspect * Aspect));
Lens = (Lens - (VignetteCentre.xy - 0.5f)) * VignetteIntensity;
const float Falloff = VignetteIntensity > 0.0f ? Square(rcp(dot(Lens, Lens) + 1.0f)) : 1.0f;
const float3 Vignette = lerp(VignetteColour.rgb, 1.0f, Falloff);

return Light / max(Vignette * SceneColourTint.rgb, 1e-4f);"""

DEFAULT_TEXTURE = "/Engine/EngineResources/DefaultVolumeTexture"

mel = unreal.MaterialEditingLibrary


def _named_input(name):
    custom_input = unreal.CustomInput()
    custom_input.set_editor_property("input_name", name)
    return custom_input


def _connect(source, target, target_input):
    if not mel.connect_material_expressions(source, "", target, target_input):
        raise RuntimeError("can't connect {} to {}".format(source.get_name(), target_input))


def make_node(material, x, y):
    """The display inverse node with its parameters connected; its Colour input is left to the caller."""
    node = mel.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    shape(node)
    connect_parameters(material, node, x, y)
    return node


def shape(node):
    node.set_editor_property("description", DESCRIPTION)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property("inputs", [_named_input(name) for name in INPUTS])
    node.set_editor_property("code", CODE)


def connect_parameters(material, node, x, y):
    texture = mel.create_material_expression(material, unreal.MaterialExpressionTextureObjectParameter, x - 400, y + 150)
    texture.set_editor_property("parameter_name", TEXTURE)
    texture.set_editor_property("texture", unreal.load_asset(DEFAULT_TEXTURE))
    _connect(texture, node, TEXTURE)

    for index, name in enumerate(SCALARS):
        scalar = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x - 400, y + 300 + index * 100)
        scalar.set_editor_property("parameter_name", name)
        _connect(scalar, node, name)

    defaults = {"VignetteCentre": unreal.LinearColor(0.5, 0.5, 0.0, 0.0),
                "VignetteColour": unreal.LinearColor(0.0, 0.0, 0.0, 1.0),
                "SceneColourTint": unreal.LinearColor(1.0, 1.0, 1.0, 1.0)}
    for index, name in enumerate(VECTORS):
        vector = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, x - 400, y + 400 + index * 150)
        vector.set_editor_property("parameter_name", name)
        vector.set_editor_property("default_value", defaults[name])
        _connect(vector, node, name)
