"""Bot: Writes the project's animation Blueprints and retargeters back to their text in ContentSource, after editing them
in the editor. Run headless:
  UnrealEditor-Cmd.exe <project> -run=pythonscript -script=<this file, forward slashes> -unattended -nullrhi"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import anim_blueprints
import content_list
import content_source
import retargeters

content_source.load(content_list.METAHUMAN_RIG)
for kind, paths in ((anim_blueprints, content_list.ANIM_BLUEPRINTS), (retargeters, content_list.RETARGETERS)):
    for path in paths:
        content_source.write(path, kind.describe(content_source.load(path)))
        unreal.log(f"FFXCONTENT exported {path}")
