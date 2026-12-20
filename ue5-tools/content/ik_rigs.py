"""Bot: The humanoid IK rig, whose chains FFXBridge's C++ holds (FFXHumanoidRigChains.cpp)."""
import unreal

import content_source


def generate(asset_path):
    rig = content_source.create(asset_path, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    if not unreal.FFXHumanoidRigLibrary.add_humanoid_chains(rig):
        raise RuntimeError(f"{asset_path}: the rig refused a chain")
    content_source.save(rig)
    return rig
