"""Builds Mods/ExampleMenuMod's WBP_ExampleMenu: a widget Blueprint made from UFFXMenu, with no C++.

Run headless with Epic's UMG toolset and the mod enabled:
UnrealEditor-Cmd.exe FFXUE5Bridge.uproject -run=pythonscript -script=<this file> -EnablePlugins=UMGToolSet,ExampleMenuMod -unattended -nullrhi
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "content"))
import content_source

FOLDER = "/ExampleMenuMod"
NAME = "WBP_ExampleMenu"

tools = unreal.get_default_object(unreal.load_class(None, "/Script/UMGToolSet.UMGToolSet"))


def call(function, *args):
    return tools.call_method(function, args=args)


def add(blueprint, widget_class, name, parent):
    return call("AddWidget", blueprint, widget_class, name, parent, -1).get_editor_property("widget")


def text(widget, value, size):
    widget.set_editor_property("text", unreal.Text(value))
    font = widget.get_editor_property("font")
    font.set_editor_property("size", size)
    widget.set_editor_property("font", font)


path = f"{FOLDER}/{NAME}"
content_source.remove(path)

blueprint = call("CreateWidgetBlueprint", FOLDER, NAME, unreal.load_class(None, "/Script/FFXBridge.FFXMenu"))

backdrop = add(blueprint, unreal.Border, "Backdrop", None)
backdrop.set_editor_property("brush_color", unreal.LinearColor(0.05, 0.0, 0.15, 0.85))
backdrop.set_editor_property("horizontal_alignment", unreal.HorizontalAlignment.H_ALIGN_CENTER)
backdrop.set_editor_property("vertical_alignment", unreal.VerticalAlignment.V_ALIGN_CENTER)

column = add(blueprint, unreal.VerticalBox, "Column", backdrop)
text(add(blueprint, unreal.TextBlock, "Title", column), "Example Menu Mod", 40)
text(add(blueprint, unreal.TextBlock, "Note", column), "A widget Blueprint holds the menu slot. Escape, Start and Back resume.", 20)

if not call("CompileWidgetBlueprint", blueprint):
    raise RuntimeError(f"{path} didn't compile")
unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
unreal.log(f"create_example_menu: saved {path}")
