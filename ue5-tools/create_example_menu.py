"""Builds Mods/ExampleMenuMod's WBP_ExampleMenu: a widget Blueprint made from UFFXMenu, with no C++.

Run headless with the mod enabled:
UnrealEditor-Cmd.exe FFXUE5Bridge.uproject -run=pythonscript -script=<this file> -EnablePlugins=ExampleMenuMod -unattended -nullrhi
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "content"))
import content_source

FOLDER = "/ExampleMenuMod"
NAME = "WBP_ExampleMenu"

widgets = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)


def add(blueprint, widget_class, name, parent):
    return widgets.create_and_add_widget(blueprint, widget_class, name, parent).get_editor_property("widget")


def text(widget, value, size):
    widget.set_editor_property("text", unreal.Text(value))
    font = widget.get_editor_property("font")
    font.set_editor_property("size", size)
    widget.set_editor_property("font", font)


path = f"{FOLDER}/{NAME}"
content_source.remove(path)

blueprint = widgets.create_widget_blueprint(FOLDER, NAME, unreal.load_class(None, "/Script/FFXBridge.FFXMenu"))

backdrop = add(blueprint, unreal.Border, "Backdrop", None)
backdrop.set_editor_property("brush_color", unreal.LinearColor(0.05, 0.0, 0.15, 0.85))
backdrop.set_editor_property("horizontal_alignment", unreal.HorizontalAlignment.H_ALIGN_CENTER)
backdrop.set_editor_property("vertical_alignment", unreal.VerticalAlignment.V_ALIGN_CENTER)

column = add(blueprint, unreal.VerticalBox, "Column", backdrop)
text(add(blueprint, unreal.TextBlock, "Title", column), "Example Menu Mod", 40)
text(add(blueprint, unreal.TextBlock, "Note", column), "A widget Blueprint holds the menu slot. Escape, Start and Back resume.", 20)

if not widgets.compile_widget_blueprint(blueprint):
    raise RuntimeError(f"{path} didn't compile")
unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
unreal.log(f"create_example_menu: saved {path}")
