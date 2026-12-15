"""Batch-import 65 Web GLB assets + 6 V1 Sundown knives into /Game/Frontier/Models/* without touching existing UE5 assets."""
from pathlib import Path
import json
import traceback
import unreal as ue

PROJECT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
REPO_ROOT = PROJECT.parent.parent
WEB_MODELS = REPO_ROOT / "public" / "assets" / "models"
V1_KNIVES = REPO_ROOT / "raw_models" / "v1_backups"
STAGE_ROOT = PROJECT / "Intermediate" / "WebpToPngStage"
OUT_JSON = PROJECT / "Saved" / "Plaza" / "imported_web_assets.json"

ASSET = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()

PROTECTED_PREFIXES = (
    "/Game/SaintCity",
    "/Game/Frontier/Emotes",
    "/Game/Frontier/Models/AWM",
    "/Game/Frontier/Models/Drone",
    "/Game/Frontier/Models/HandLeft",
    "/Game/Frontier/Models/HandRight",
    "/Game/Frontier/Models/Jiahao",
)

GROUPS = {
    "Props": (
        WEB_MODELS,
        [
            "dynamite_c4.glb",
            "grapple_anchor.glb",
            "jump_pad.glb",
            "loot_chest.glb",
            "saloon_saddle.glb",
            "sarsaparilla_bottle.glb",
            "shrine_blood.glb",
            "shrine_mountain.glb",
            "slot_machine.glb",
            "supply_crate.glb",
            "upgrade_forge.glb",
            "vault_coin.glb",
            "vault_portal.glb",
        ],
    ),
    "Weapons": (
        WEB_MODELS,
        [
            "coach_shotgun.glb",
            "gatling.glb",
            "plunger_detonator.glb",
            "rail_rifle.glb",
            "revolver.glb",
            "winchester.glb",
        ],
    ),
    "Hands": (
        WEB_MODELS,
        [
            "fp_hand_left_open.glb",
            "fp_hand_left_plunger.glb",
            "fp_hand_right_knife.glb",
            "fp_hand_right_open.glb",
            "fp_hand_right_thumb.glb",
        ],
    ),
    "Enemies": (
        WEB_MODELS,
        [
            "goblin.glb",
            "loader.glb",
            "archon.glb",
            "bastion.glb",
            "boss.glb",
            "juggernaut.glb",
            "leviathan.glb",
            "prism.glb",
            "pulsar.glb",
            "raider.glb",
            "reaper.glb",
            "stalker.glb",
            "tesseract.glb",
            "trooper.glb",
            "weaver.glb",
        ],
    ),
    "World": (
        WEB_MODELS,
        [
            "cannon_artillery.glb",
            "canyon_mesa.glb",
            "clockwork_observatory.glb",
            "covered_wagon.glb",
            "frontier_church.glb",
            "gallows_arch.glb",
            "grain_barn.glb",
            "hitching_post.glb",
            "kerosene_lantern.glb",
            "mine_delve_gate.glb",
            "mine_headframe.glb",
            "saguaro_cactus.glb",
            "smelter_furnace.glb",
            "steam_locomotive.glb",
            "telegraph_pole.glb",
            "train_boxcar.glb",
            "train_caboose.glb",
            "wagon_wheel.glb",
            "wanted_board.glb",
        ],
    ),
    "WorldTownAlt": (
        WEB_MODELS,
        [
            "frontier_bank.glb",
            "saloon_facade.glb",
            "sheriff_office.glb",
            "stagecoach.glb",
            "water_tower.glb",
            "wind_mill.glb",
            "wooden_barrel.glb",
        ],
    ),
    "Knives": (
        V1_KNIVES,
        [
            "butterfly.glb",
            "karambit.glb",
            "katana.glb",
            "kunai.glb",
            "phase.glb",
            "scythe.glb",
        ],
    ),
}

report = {
    "total_planned": 0,
    "total_succeeded": 0,
    "groups": {},
    "errors": [],
}

# Pre-flight validation before importing anything
plan = []
for group, (src_dir, files) in GROUPS.items():
    dst_folder = f"/Game/Frontier/Models/{group}"
    for pfx in PROTECTED_PREFIXES:
        assert not dst_folder.startswith(pfx), f"Refusing protected destination: {dst_folder}"
    for fname in files:
        src = src_dir / fname
        if not src.exists():
            raise FileNotFoundError(f"Missing source GLB: {src}")
        plan.append((group, src, dst_folder))

report["total_planned"] = len(plan)
ue.log(f"FRONTIER_WEB_IMPORT_START count={len(plan)}")

for idx, (group, src, dst_folder) in enumerate(plan, 1):
    stem = src.stem
    stem_folder = f"{dst_folder}/{stem}"
    staged = STAGE_ROOT / group / src.name
    import_src = staged if staged.exists() else src
    try:
        already_imported = False
        candidate_paths = []
        seen = set()

        if ASSET.does_directory_exist(stem_folder):
            existing = ASSET.list_assets(stem_folder, recursive=True, include_folder=False)
            for p in existing:
                obj = ASSET.load_asset(p)
                if obj and isinstance(obj, (ue.StaticMesh, ue.SkeletalMesh)):
                    already_imported = True
                    break
            if already_imported:
                for p in existing:
                    if p not in seen:
                        seen.add(p)
                        candidate_paths.append(p)

        if not already_imported:
            task = ue.AssetImportTask()
            task.set_editor_property("filename", str(import_src))
            task.set_editor_property("destination_path", dst_folder)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", True)
            task.set_editor_property("replace_existing", True)
            TOOLS.import_asset_tasks([task])

            imported_paths = list(task.get_editor_property("imported_object_paths") or [])
            for p in imported_paths:
                if p not in seen:
                    seen.add(p)
                    candidate_paths.append(p)
            if ASSET.does_directory_exist(stem_folder):
                for p in ASSET.list_assets(stem_folder, recursive=True, include_folder=False):
                    if p not in seen:
                        seen.add(p)
                        candidate_paths.append(p)

        items = []
        mesh_count = 0
        for asset_path in candidate_paths:
            obj = ASSET.load_asset(asset_path)
            if not obj:
                continue
            cls = obj.get_class().get_name()
            info = {"path": asset_path, "class": cls}
            dirty = False
            if isinstance(obj, ue.StaticMesh):
                mesh_count += 1
                ns = obj.get_editor_property("nanite_settings")
                if bool(ns.get_editor_property("enabled")):
                    ns.set_editor_property("enabled", False)
                    obj.set_editor_property("nanite_settings", ns)
                    info["nanite_disabled"] = True
                    dirty = True
                b = obj.get_bounding_box()
                info["bounds_min"] = [round(b.min.x, 1), round(b.min.y, 1), round(b.min.z, 1)]
                info["bounds_max"] = [round(b.max.x, 1), round(b.max.y, 1), round(b.max.z, 1)]
            elif isinstance(obj, ue.SkeletalMesh):
                mesh_count += 1
                b = obj.get_bounds()
                info["bounds_origin"] = [round(b.origin.x, 1), round(b.origin.y, 1), round(b.origin.z, 1)]
                info["bounds_extent"] = [round(b.box_extent.x, 1), round(b.box_extent.y, 1), round(b.box_extent.z, 1)]
                skel = obj.get_editor_property("skeleton")
                if skel:
                    info["skeleton"] = skel.get_path_name()
            if (not already_imported) or dirty:
                ASSET.save_loaded_asset(obj, only_if_is_dirty=False)
            items.append(info)

        if mesh_count == 0:
            err = f"No StaticMesh or SkeletalMesh imported for {group}/{src.name} (found {len(items)} objects)"
            report["errors"].append(err)
            ue.log_error(err)
        else:
            report["total_succeeded"] += 1

        report["groups"].setdefault(group, {})[src.name] = {
            "source": str(src),
            "imported_from": str(import_src),
            "reused_existing": already_imported,
            "destination": dst_folder,
            "mesh_count": mesh_count,
            "assets": items,
        }
        tag = "REUSED" if already_imported else "IMPORTED"
        ue.log(f"FRONTIER_WEB_IMPORT [{idx}/{len(plan)}] {tag} {group}/{src.name} -> {len(items)} assets ({mesh_count} meshes)")
    except Exception:
        tb = traceback.format_exc()
        report["errors"].append(f"{group}/{src.name}: {tb}")
        ue.log_error(f"FRONTIER_WEB_IMPORT_ERR {group}/{src.name}: {tb}")

OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
OUT_JSON.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
ue.log(
    f"FRONTIER_WEB_IMPORT_DONE succeeded={report['total_succeeded']}/{report['total_planned']} errors={len(report['errors'])}"
)
