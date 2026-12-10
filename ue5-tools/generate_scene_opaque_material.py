# Generates /Game/Materials/M_FFXSceneOpaque, the material UFFXSceneMirrorQuad lays FFX's opaque scene into UE5's base
# pass with: M_FFXSceneMirror with its colour node swapped for ffx_display_inverse_node's, keeping the FFX colour feeding
# it, and without the divide by eye adaptation it feeds, so exposure shows on FFX's scene as on UE5's.
# Run headless against the project:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nosplash -nullrhi
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ffx_display_inverse_node

SOURCE = "/Game/Materials/M_FFXSceneMirror"
TARGET = "/Game/Materials/M_FFXSceneOpaque"
SOURCE_COLOUR_NODE = "FFX FilmToneMapInverse"

lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# A headless editor hasn't scanned the folder yet, so an earlier run's asset would look absent.
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/Materials"], True)


def find_colour_node(material):
    seen, stack = set(), [mel.get_material_property_input_node(material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)]
    while stack:
        node = stack.pop()
        if node is None or node.get_name() in seen:
            continue
        seen.add(node.get_name())
        if isinstance(node, unreal.MaterialExpressionCustom) and node.get_editor_property("description") == SOURCE_COLOUR_NODE:
            return node
        stack.extend(mel.get_inputs_for_material_expression(material, node))
    raise RuntimeError("{} has no '{}' node".format(SOURCE, SOURCE_COLOUR_NODE))


def subtree(material, node):
    nodes, stack = {}, [node]
    while stack:
        node = stack.pop()
        if node is None or node.get_name() in nodes:
            continue
        nodes[node.get_name()] = node
        stack.extend(mel.get_inputs_for_material_expression(material, node))
    return list(nodes.values())


def is_exposure_divide(material, node, colour_node):
    if not isinstance(node, unreal.MaterialExpressionDivide):
        return False
    dividend, divisor = mel.get_inputs_for_material_expression(material, node)[:2]
    return dividend == colour_node and any(isinstance(n, unreal.MaterialExpressionEyeAdaptation) for n in subtree(material, divisor))


def remove_exposure_divide(material, colour_node):
    emissive = mel.get_material_property_input_node(material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    for consumer in subtree(material, emissive):
        inputs = mel.get_inputs_for_material_expression(material, consumer)
        names = mel.get_material_expression_input_names(consumer)
        for name, divide in zip(names, inputs):
            if divide is None or not is_exposure_divide(material, divide, colour_node):
                continue
            divisor = mel.get_inputs_for_material_expression(material, divide)[1]
            if not mel.connect_material_expressions(colour_node, "", consumer, name):
                raise RuntimeError("can't connect '{}' past the exposure divide".format(SOURCE_COLOUR_NODE))
            for node in [divide] + subtree(material, divisor):
                mel.delete_material_expression(material, node)
            return
    raise RuntimeError("{} has no '{}' divided by eye adaptation".format(SOURCE, SOURCE_COLOUR_NODE))


def make_material():
    if lib.does_asset_exist(TARGET):
        lib.delete_asset(TARGET)
    material = lib.duplicate_asset(SOURCE, TARGET)
    if not material:
        raise RuntimeError("can't copy {} to {}".format(SOURCE, TARGET))

    node = find_colour_node(material)
    colour = mel.get_inputs_for_material_expression(material, node)[0]
    ffx_display_inverse_node.shape(node)
    if not mel.connect_material_expressions(colour, "", node, "Colour"):
        raise RuntimeError("can't reconnect the FFX colour")
    ffx_display_inverse_node.connect_parameters(
        material, node, node.get_editor_property("material_expression_editor_x"), node.get_editor_property("material_expression_editor_y"))
    remove_exposure_divide(material, node)

    mel.recompile_material(material)
    if not lib.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("can't save {}".format(TARGET))
    unreal.log("FFXMOD saved {}".format(TARGET))


make_material()
