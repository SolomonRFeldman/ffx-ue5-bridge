"""Bot: The project's two levels: the one the game starts in, and the base every FFX room stacks on."""
import unreal

BASE_LEVEL = "/Game/Levels/BaseLevel"
ROOM_BASE = "/Game/FFX/Levels/RoomBase"

# Bot: Exposure and local exposure held neutral, so a room looks as lit.
ROOM_POST_PROCESS = ("(bOverride_AutoExposureMinBrightness=True,bOverride_AutoExposureMaxBrightness=True,bOverride_AutoExposureBias=True,"
                     "bOverride_LocalExposureHighlightContrastScale=True,bOverride_LocalExposureShadowContrastScale=True,"
                     "AutoExposureMinBrightness=0.000000,AutoExposureMaxBrightness=0.000000)")


def _levels():
    return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def _new_level(path):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    if not _levels().new_level(path):
        raise RuntimeError(f"can't create {path}")


def _save_level(path):
    if not _levels().save_current_level():
        raise RuntimeError(f"can't save {path}")


def _spawn(actor_class, label):
    actor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(actor_class, unreal.Vector())
    actor.set_actor_label(label)
    return actor


def _add_component(actor, component_class):
    subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    root = subobjects.k2_gather_subobject_data_for_instance(actor)[0]
    _, failure = subobjects.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=component_class))
    component = actor.get_component_by_class(component_class)
    if not component:
        raise RuntimeError(f"can't add {component_class} to {actor.get_actor_label()}: {failure}")
    return component


def _claim_lighting(actor):
    _add_component(actor, unreal.FFXRoomReplacementComponent).set_editor_property("room_parts", [unreal.FFXRoomPart.LIGHTING])


def _generate_base_level():
    _new_level(BASE_LEVEL)
    _add_component(_spawn(unreal.PlayerStart, "PlayerStart"), unreal.FFXBridgeComponent)
    settings = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings()
    settings.set_editor_property("default_game_mode", unreal.FFXBridgeGameMode.static_class())
    settings.set_editor_property("navigation_system_config", None)
    _save_level(BASE_LEVEL)


def _generate_room_base():
    _new_level(ROOM_BASE)
    volume = _spawn(unreal.PostProcessVolume, "PostProcess")
    post_process = unreal.PostProcessSettings()
    post_process.import_text(ROOM_POST_PROCESS)
    volume.set_editor_property("settings", post_process)
    volume.set_editor_property("unbound", True)
    _claim_lighting(volume)
    _claim_lighting(_spawn(unreal.FFXWindSource, "Wind"))
    _spawn(unreal.FFXRoomLights, "FFXRoomLights")
    _save_level(ROOM_BASE)


def generate():
    _generate_room_base()
    _generate_base_level()
