"""Bot: The base skeleton every MetaHuman is built on, with FFX's bones added: Epic's own, copied from the engine's MetaHuman
plugin to where the MetaHuman builder looks for it. The builder keeps one marked with its engine's version, and replaces
an older one with Epic's, so this runs again before MetaHumans are built in a newer engine."""
import unreal

import content_source


def generate(asset_path, text):
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        unreal.EditorAssetLibrary.delete_asset(asset_path)
    folder, name = asset_path.rsplit("/", 1)
    skeleton = unreal.AssetToolsHelpers.get_asset_tools().duplicate_asset(name, folder, content_source.load(text["copied_from"]))
    if not skeleton:
        raise RuntimeError(f"can't copy {text['copied_from']} to {asset_path}")
    for bone in text["bones"]:
        transform = unreal.Transform()
        transform.translation = unreal.Vector(*bone["translation"])
        transform.rotation = unreal.Quat(*bone["rotation"])
        if not unreal.FFXSkeletonLibrary.add_bone(skeleton, bone["name"], bone["parent"], transform):
            raise RuntimeError(f"{asset_path}: can't add {bone['name']} under {bone['parent']}")
    version = ".".join(unreal.SystemLibrary.get_engine_version().split(".")[:2])
    unreal.EditorAssetLibrary.set_metadata_tag(skeleton, "MHAssetVersion", version)
    content_source.save(skeleton)
    return skeleton
