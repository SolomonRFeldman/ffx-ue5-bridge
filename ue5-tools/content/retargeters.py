"""Bot: IK retargeters as text: their rigs, ops with settings, and each side's retarget pose."""
import os
import re
import tempfile

import unreal

import content_source

SIDES = {"source": unreal.RetargetSourceOrTarget.SOURCE, "target": unreal.RetargetSourceOrTarget.TARGET}


def _controller(asset):
    return unreal.IKRetargeterController.get_controller(asset)


def _names_in(asset):
    """Bot: A pose only answers for a bone asked by name, and the rigs needn't have a mesh to list them, so every name in
    the asset's own text is asked."""
    task = unreal.AssetExportTask()
    task.object = asset
    task.filename = os.path.join(tempfile.mkdtemp(), "asset.t3d")
    task.automated, task.prompt, task.replace_identical = True, False, True
    task.exporter = unreal.ObjectExporterT3D()
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError(f"can't export {asset.get_path_name()}")
    with open(task.filename, "rb") as file:
        raw = file.read()
    text = raw.decode("utf-16") if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else raw.decode("utf-8", "replace")
    # Bot: Unreal's names ignore case, so a bone and a chain of the same name are one.
    return sorted({name.lower() for name in re.findall(r'"([A-Za-z0-9_]+)"', text)})


def describe(asset):
    controller = _controller(asset)
    bones = _names_in(asset)
    ops = []
    for i in range(controller.get_num_retarget_ops()):
        op, name = controller.get_op_controller(i), controller.get_op_name(i)
        ops.append({"name": str(name), "type": type(op).__name__.removesuffix("Controller"), "enabled": controller.get_retarget_op_enabled(i),
                    "parent": str(controller.get_parent_op_by_name(name)), "settings": op.get_settings().export_text()})
    poses = {}
    for side, value in SIDES.items():
        turns = {bone: controller.get_rotation_offset_for_retarget_pose_bone(bone, value) for bone in bones}
        root = controller.get_root_offset_in_retarget_pose(value)
        poses[side] = {"name": str(controller.get_current_retarget_pose_name(value)), "root": [root.x, root.y, root.z],
                       "bones": {bone: [q.x, q.y, q.z, q.w] for bone, q in turns.items() if abs(q.w) < 0.9999999}}
    return {"rigs": {side: content_source.path_of(controller.get_ik_rig(value)) for side, value in SIDES.items()}, "ops": ops, "poses": poses}


def generate(asset_path, text):
    asset = content_source.create(asset_path, unreal.IKRetargeter, unreal.IKRetargetFactory())
    controller = _controller(asset)
    rigs = {side: content_source.load(path) for side, path in text["rigs"].items()}
    for side, rig in rigs.items():
        controller.set_ik_rig(SIDES[side], rig)
    controller.remove_all_ops()
    for op in text["ops"]:
        index = controller.add_retarget_op(f"/Script/IKRig.{op['type']}Op")
        if index < 0:
            raise RuntimeError(f"{asset_path}: can't add op {op['type']}")
        controller.set_op_name(op["name"], index)
        controller.set_retarget_op_enabled(index, op["enabled"])
    for op in text["ops"]:
        if op["parent"] != "None":
            controller.set_parent_op_by_name(op["name"], op["parent"])
    for side, rig in rigs.items():
        controller.assign_ik_rig_to_all_ops(SIDES[side], rig)
    for index, op in enumerate(text["ops"]):
        op_controller = controller.get_op_controller(index)
        settings = op_controller.get_settings()
        settings.import_text(op["settings"])
        if isinstance(op_controller, unreal.IKRetargetRootMotionController):
            op_controller.set_source_root_bone(settings.get_editor_property("source_root").get_editor_property("bone_name"))
        op_controller.set_settings(settings)
    for side, pose in text["poses"].items():
        value = SIDES[side]
        if pose["name"] != str(controller.get_current_retarget_pose_name(value)):
            controller.create_retarget_pose(pose["name"], value)
            controller.set_current_retarget_pose(pose["name"], value)
        for bone, turn in pose["bones"].items():
            controller.set_rotation_offset_for_retarget_pose_bone(bone, unreal.Quat(*turn), value)
        controller.set_root_offset_in_retarget_pose(unreal.Vector(*pose["root"]), value)
    content_source.save(asset)
    return asset
