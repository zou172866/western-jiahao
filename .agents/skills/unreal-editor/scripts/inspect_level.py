"""Run inside Unreal Editor. Read the loaded editor world without changing it."""
import json
import unreal


def inspect_level():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not world:
        raise RuntimeError("Open a level in the editor before inspecting it.")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    selected = actors.get_selected_level_actors()
    report = {
        "project": unreal.Paths.get_project_file_path(),
        "world": world.get_path_name(),
        "loaded_actor_count": len(actors.get_all_level_actors()),
        "selected_count": len(selected),
        "selected_sample": [
            {"label": a.get_actor_label(), "class": a.get_class().get_name()}
            for a in list(selected)[:8]
        ],
    }
    unreal.log("ANTIGRAVITY_UE_READBACK " + json.dumps(report, ensure_ascii=False))


inspect_level()
