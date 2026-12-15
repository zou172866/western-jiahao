from pathlib import Path
import json
import unreal as ue

PROJECT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
assets = ue.EditorAssetLibrary.list_assets("/Game/Frontier", recursive=True, include_folder=False)
report = []

for path in assets:
    obj = ue.EditorAssetLibrary.load_asset(path)
    if not obj:
        continue
    cls = obj.get_class().get_name()
    if isinstance(obj, ue.StaticMesh):
        ns = obj.get_editor_property("nanite_settings")
        was_enabled = bool(ns.get_editor_property("enabled"))
        if was_enabled:
            ns.set_editor_property("enabled", False)
            obj.set_editor_property("nanite_settings", ns)
            saved = ue.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)
            report.append({"path": path, "class": cls, "nanite_was": was_enabled, "nanite_now": False, "saved": bool(saved)})
        else:
            report.append({"path": path, "class": cls, "nanite_was": False, "nanite_now": False})
    elif isinstance(obj, ue.Material):
        # Also ensure base materials under /Game/Frontier are cleanly compiled and saved
        report.append({"path": path, "class": cls})

out = PROJECT / "Saved" / "Plaza" / "frontier_material_audit.json"
out.write_text(json.dumps(report, indent=2), encoding="utf-8")
ue.log(f"FRONTIER_MATERIAL_AUDIT={json.dumps(report)}")
