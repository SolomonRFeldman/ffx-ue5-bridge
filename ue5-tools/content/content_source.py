"""Bot: Where the project's generated assets live as text: /Game/<path> is ContentSource/<path>.json."""
import json
import os

import unreal

ROOT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "ContentSource")


def file_of(asset_path):
    return os.path.join(ROOT, asset_path.removeprefix("/Game/") + ".json")


def read(asset_path):
    with open(file_of(asset_path), encoding="utf-8") as file:
        return json.load(file)


def write(asset_path, text):
    path = file_of(asset_path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as file:
        file.write(json.dumps(text, indent=1) + "\n")


def remove(asset_path):
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path) and not unreal.EditorAssetLibrary.delete_asset(asset_path):
        raise RuntimeError(f"can't delete {asset_path}")


def create(asset_path, asset_class, factory):
    folder, name = asset_path.rsplit("/", 1)
    remove(asset_path)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, asset_class, factory)
    if not asset:
        raise RuntimeError(f"can't create {asset_path}")
    return asset


def save(asset):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"can't save {asset.get_path_name()}")


def path_of(asset):
    return asset.get_path_name() if asset else None


def load(path):
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError(f"{path} isn't there")
    return asset
