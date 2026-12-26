"""Bot: Builds the project's whole Content folder from the repo's text and scripts. Run through generate-content.ps1."""
import os
import runpy
import sys
import traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import anim_blueprints
import content_list
import content_source
import ik_rigs
import levels
import retargeters
import skeletons

SCRIPTS = ("create_menu_input", "create_photo_mode_input", "generate_battle_look_function", "generate_realized_weapon_material",
           "generate_realized_model_materials", "generate_room_fog_material", "generate_room_shade_light_function",
           "generate_scene_opaque_material", "generate_scene_transparent_material")

steps = [(name, lambda name=name: runpy.run_path(os.path.join(HERE, name + ".py"), run_name="__main__")) for name in SCRIPTS]
steps.append((content_list.METAHUMAN_SKELETON,
              lambda: skeletons.generate(content_list.METAHUMAN_SKELETON, content_source.read(content_list.METAHUMAN_SKELETON))))
steps.append((content_list.HUMANOID_RIG, lambda: ik_rigs.generate(content_list.HUMANOID_RIG)))
steps.append((content_list.METAHUMAN_RIG, lambda: content_source.load(content_list.METAHUMAN_RIG)))
# Bot: ABP_FFXMetaHuman names its retargeter, so the retargeters come first.
for kind, paths in ((retargeters, content_list.RETARGETERS), (anim_blueprints, content_list.ANIM_BLUEPRINTS)):
    steps += [(path, lambda kind=kind, path=path: kind.generate(path, content_source.read(path))) for path in paths]
steps.append(("levels", levels.generate))

failed = []
for name, step in steps:
    try:
        step()
        unreal.log(f"FFXCONTENT built {name}")
    except BaseException:
        failed.append(name)
        unreal.log_error(f"FFXCONTENT failed {name}: {traceback.format_exc()}")
unreal.log(f"FFXCONTENT done, {len(failed)} of {len(steps)} failed {failed}")
