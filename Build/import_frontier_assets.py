"""Import native GLB gameplay & character assets into /Game/Frontier/Models without touching /Game/SaintCity."""
from pathlib import Path
import json
import traceback
import unreal as ue

PROJECT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
NATIVE_DATA = PROJECT.parent.parent / "native" / "data"
OUT_JSON = PROJECT / "Saved" / "Plaza" / "imported_assets.json"
ASSET = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()

IMPORTS = [
    ("drone.glb", "/Game/Frontier/Models/Drone"),
    ("awm.glb", "/Game/Frontier/Models/AWM"),
    ("fp_hand_left.glb", "/Game/Frontier/Models/HandLeft"),
    ("fp_hand_right.glb", "/Game/Frontier/Models/HandRight"),
    ("jiahao.glb", "/Game/Frontier/Models/Jiahao"),
]

report = {"imported": {}, "errors": []}

try:
    for filename, dst_folder in IMPORTS:
        src = NATIVE_DATA / filename
        assert src.exists(), f"Missing source GLB: {src}"
        task = ue.AssetImportTask()
        task.set_editor_property("filename", str(src))
        task.set_editor_property("destination_path", dst_folder)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        task.set_editor_property("replace_existing", True)
        TOOLS.import_asset_tasks([task])

        found = ASSET.list_assets(dst_folder, recursive=True, include_folder=False)
        items = []
        for asset_path in found:
            obj = ASSET.load_asset(asset_path)
            if not obj:
                continue
            info = {"path": asset_path, "class": obj.get_class().get_name()}
            if isinstance(obj, ue.StaticMesh):
                b = obj.get_bounding_box()
                info["bounds_min"] = [round(b.min.x, 1), round(b.min.y, 1), round(b.min.z, 1)]
                info["bounds_max"] = [round(b.max.x, 1), round(b.max.y, 1), round(b.max.z, 1)]
            elif isinstance(obj, ue.SkeletalMesh):
                b = obj.get_bounds()
                info["bounds_origin"] = [round(b.origin.x, 1), round(b.origin.y, 1), round(b.origin.z, 1)]
                info["bounds_extent"] = [round(b.box_extent.x, 1), round(b.box_extent.y, 1), round(b.box_extent.z, 1)]
                skel = obj.get_editor_property("skeleton")
                if skel:
                    info["skeleton"] = skel.get_path_name()
            ASSET.save_loaded_asset(obj, only_if_is_dirty=False)
            items.append(info)
        report["imported"][filename] = items
        ue.log(f"FRONTIER_IMPORT {filename} -> {len(items)} assets")

    # Also import Jiahao plaque & reference textures into /Game/Frontier/UI
    for tex_name in ("T_Jiahao_Plaque.png", "T_Jiahao_Reference.png"):
        src = PROJECT / "Content" / "Frontier" / "UI" / tex_name
        if src.exists():
            task = ue.AssetImportTask()
            task.set_editor_property("filename", str(src))
            task.set_editor_property("destination_path", "/Game/Frontier/UI")
            task.set_editor_property("destination_name", src.stem)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", True)
            task.set_editor_property("replace_existing", True)
            TOOLS.import_asset_tasks([task])
            asset_path = "/Game/Frontier/UI/" + src.stem
            obj = ASSET.load_asset(asset_path)
            if obj:
                obj.set_editor_property("never_stream", True)
                obj.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_UI)
                ASSET.save_loaded_asset(obj, only_if_is_dirty=False)
                report["imported"][tex_name] = [{"path": asset_path, "class": obj.get_class().get_name()}]

except Exception:
    report["errors"].append(traceback.format_exc())
    ue.log_error(traceback.format_exc())

OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
OUT_JSON.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
ue.log("FRONTIER_IMPORT_DONE " + str(len(report["errors"])) + " errors")
