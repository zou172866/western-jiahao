from pathlib import Path
import json, unreal as ue
PROJECT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
src = PROJECT / "SourceArt" / "FrontierImport" / "awm_clean.glb"
dst = "/Game/Frontier/Models/AWM"
task = ue.AssetImportTask()
task.set_editor_property("filename", str(src))
task.set_editor_property("destination_path", dst)
task.set_editor_property("automated", True)
task.set_editor_property("save", True)
task.set_editor_property("replace_existing", True)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
found = ue.EditorAssetLibrary.list_assets(dst, recursive=True, include_folder=False)
items = []
for p in found:
    obj = ue.EditorAssetLibrary.load_asset(p)
    if not obj: continue
    info = {"path": p, "class": obj.get_class().get_name()}
    if isinstance(obj, ue.StaticMesh):
        b = obj.get_bounding_box()
        info["bounds_min"] = [round(b.min.x,1), round(b.min.y,1), round(b.min.z,1)]
        info["bounds_max"] = [round(b.max.x,1), round(b.max.y,1), round(b.max.z,1)]
    ue.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)
    items.append(info)
(PROJECT / "Saved" / "Plaza" / "imported_awm.json").write_text(json.dumps(items, indent=2), encoding="utf-8")
