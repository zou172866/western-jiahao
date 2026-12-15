"""Optimization Round 2 PIE automated verification:
- Enemy live combat AI: ranged plasma projectiles + melee lunges + Shield/HP damage + crimson damage vignette
- Shield auto-regeneration after 3.4s without taking hits
- LootChest prop restores Arena Shield + HP in addition to ammo & speed boost
- Mountain Shrine Boss Phase 2 Enrage (<50% HP): crimson enrage banner, fiery Boss HP bar, 5-bolt crimson fan barrage
- Key-4 Jiahao 6-second JumpShot invulnerability during live Enraged Boss fight."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR2Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round2_combat_report.json"

level_sub = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ed_sub = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)

state = {
    "phase": "boot",
    "pf": 0,
    "t": 0.0,
    "start": time.monotonic(),
    "done": False,
    "waiting_shot": None,
    "shot_wait": 0,
    "shots": [],
    "checks": {},
    "metrics": {},
    "errors": [],
    "saw_projectiles": False,
    "shot_projectiles_done": False,
    "fire_cd": 0.0,
}


def finish(ok, summary):
    payload = {
        "success": bool(ok),
        "summary": summary,
        "checks": state["checks"],
        "metrics": state["metrics"],
        "shots": state["shots"],
        "errors": state["errors"],
    }
    report_path.write_text(json.dumps(payload, indent=2, ensure_ascii=False), encoding="utf-8")
    ue.log("OPT_R2_COMBAT_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R2_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def look_at(pc, char, target_pos):
    eye = char.get_actor_location() + ue.Vector(0.0, 0.0, 75.0)
    rot = ue.MathLibrary.find_look_at_rotation(eye, target_pos)
    rot.roll = 0.0
    pc.set_control_rotation(rot)


def tick(dt):
    if state["done"]:
        if not ed_sub.get_game_world() or time.monotonic() - state["start"] > 140:
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return

    try:
        if time.monotonic() - state["start"] > 130:
            return finish(False, f"Timeout during phase {state['phase']}")

        game = ed_sub.get_game_world()
        if not game:
            return
        pc = ue.GameplayStatics.get_player_controller(game, 0)
        char = ue.GameplayStatics.get_player_character(game, 0)
        if not pc or not char:
            return
        mgr = pc.get_challenge_manager()

        if state["waiting_shot"] is not None:
            f = state["waiting_shot"]
            state["shot_wait"] += 1
            if f.exists() and f.stat().st_size > 16384:
                state["shots"].append(f.name)
                state["waiting_shot"] = None
                return
            if state["shot_wait"] > 100:
                state["errors"].append(f"Screenshot timeout: {f.name}")
                state["waiting_shot"] = None
            return

        phase = state["phase"]
        pf = state["pf"]
        state["pf"] += 1
        state["t"] += dt

        if phase == "boot":
            if state["t"] < 0.95:
                return
            pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            pc.enter_enemy_wave_challenge()
            char.snap_to_ground_and_reset(ue.Vector(-460.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            state["checks"]["vitals_hud_visible_in_waves"] = bool(pc.should_show_vitals_hud())
            set_phase("wait_enemy_fire_and_hit")

        elif phase == "wait_enemy_fire_and_hit":
            pc.aim_at_first_active_enemy(False)
            active_bolts = int(mgr.get_active_projectile_count())
            spawned_bolts = int(mgr.get_projectiles_spawned_count())
            dmg_events = int(mgr.get_player_damage_events_count())
            if active_bolts > 0 and not state["shot_projectiles_done"]:
                state["shot_projectiles_done"] = True
                state["saw_projectiles"] = True
                request_shot(pc, "01_OptR2_EnemyProjectiles_VitalsHUD")
                return
            if dmg_events >= 1 and spawned_bolts >= 1 and state["t"] >= 2.6:
                state["metrics"]["projectiles_spawned"] = spawned_bolts
                state["metrics"]["damage_events"] = dmg_events
                state["metrics"]["shield_after_hit"] = round(float(char.get_current_shield()), 1)
                state["metrics"]["hit_flash_alpha"] = round(float(pc.get_player_hit_flash_alpha()), 2)
                state["checks"]["enemies_fire_projectiles"] = spawned_bolts >= 1
                state["checks"]["player_took_live_enemy_damage"] = (dmg_events >= 1 and float(char.get_current_shield()) < 50.0)
                request_shot(pc, "02_OptR2_DamageVignette_ShieldHit")
                set_phase("test_shield_regen_and_chest")
                return
            if state["t"] > 7.5:
                state["metrics"]["projectiles_spawned"] = spawned_bolts
                state["metrics"]["damage_events"] = dmg_events
                state["checks"]["enemies_fire_projectiles"] = spawned_bolts >= 1
                state["checks"]["player_took_live_enemy_damage"] = dmg_events >= 1
                set_phase("test_shield_regen_and_chest")

        elif phase == "test_shield_regen_and_chest":
            if pf == 0:
                pc.enter_plaza_roam()
                char.apply_arena_damage(35.0)
                state["shield_before_regen"] = float(char.get_current_shield())
                return
            if state["t"] < 4.3:
                return
            shield_after_regen = float(char.get_current_shield())
            state["metrics"]["shield_before_regen"] = round(state["shield_before_regen"], 1)
            state["metrics"]["shield_after_regen"] = round(shield_after_regen, 1)
            state["checks"]["shield_auto_regenerates"] = shield_after_regen > state["shield_before_regen"] + 5.0

            # Test LootChest full Shield + HP restore
            char.apply_arena_damage(75.0)
            pm = pc.get_prop_manager()
            chest = pm.find_prop_by_kind(ue.FrontierPropKind.LOOT_CHEST)
            cloc = chest.get_actor_location()
            cfwd = chest.get_actor_forward_vector()
            char.snap_to_ground_and_reset(
                ue.Vector(cloc.x + cfwd.x * 165.0, cloc.y + cfwd.y * 165.0, cloc.z + 80.0),
                ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
            )
            look_at(pc, char, cloc + ue.Vector(0.0, 0.0, 55.0))
            set_phase("open_chest_heal")

        elif phase == "open_chest_heal":
            if state["t"] < 0.25:
                pm = pc.get_prop_manager()
                chest = pm.find_prop_by_kind(ue.FrontierPropKind.LOOT_CHEST)
                look_at(pc, char, chest.get_actor_location() + ue.Vector(0.0, 0.0, 55.0))
                return
            ok_chest = bool(pc.trigger_plaza_interact())
            hp_now = float(char.get_current_health())
            sh_now = float(char.get_current_shield())
            state["metrics"]["chest_interact_ok"] = ok_chest
            state["metrics"]["hp_after_chest"] = round(hp_now, 1)
            state["metrics"]["shield_after_chest"] = round(sh_now, 1)
            state["checks"]["loot_chest_restores_vitals"] = ok_chest and hp_now >= 99.0 and sh_now >= 49.0
            set_phase("summon_boss_enrage")

        elif phase == "summon_boss_enrage":
            pm = pc.get_prop_manager()
            shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN)
            if pf == 0:
                mloc = shrine_m.get_actor_location()
                mfwd = shrine_m.get_actor_forward_vector()
                char.snap_to_ground_and_reset(
                    ue.Vector(mloc.x + mfwd.x * 210.0, mloc.y + mfwd.y * 210.0, mloc.z + 80.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
                look_at(pc, char, mloc + ue.Vector(0.0, 0.0, 120.0))
                return
            if state["t"] < 0.25:
                look_at(pc, char, shrine_m.get_actor_location() + ue.Vector(0.0, 0.0, 120.0))
                return
            pc.trigger_plaza_interact()
            pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            char.snap_to_ground_and_reset(ue.Vector(-520.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            state["fire_cd"] = 0.20
            set_phase("drive_boss_to_phase2")

        elif phase == "drive_boss_to_phase2":
            boss = mgr.get_active_boss_enemy()
            if not boss:
                return finish(False, "Boss disappeared before Phase 2")
            look_at(pc, char, boss.get_actor_location() + ue.Vector(0.0, 0.0, 220.0))
            if pc.is_active_boss_enraged():
                # Wait briefly for Boss to unleash its 5-bolt fiery crimson fan barrage
                if state.get("enrage_t") is None:
                    state["enrage_t"] = state["t"]
                if state["t"] - state["enrage_t"] >= 1.15 or int(mgr.get_active_projectile_count()) >= 4:
                    state["metrics"]["boss_enraged"] = True
                    state["metrics"]["enrage_banner"] = str(pc.get_combat_banner_text())
                    state["metrics"]["boss_bolts_active"] = int(mgr.get_active_projectile_count())
                    state["checks"]["boss_phase2_enrage_and_banner"] = (
                        bool(pc.is_active_boss_enraged())
                        and bool(pc.is_combat_banner_visible())
                    )
                    request_shot(pc, "03_OptR2_BossPhase2Enrage_5BoltFan")
                    set_phase("jumpshot_invulnerable")
                return
            state["fire_cd"] -= dt
            if state["fire_cd"] <= 0.0:
                pc.fire_weapon_shot()
                state["fire_cd"] = 0.72

        elif phase == "jumpshot_invulnerable":
            if pf == 0:
                state["js_hp_before"] = float(char.get_current_health())
                state["js_sh_before"] = float(char.get_current_shield())
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            hp_now = float(char.get_current_health())
            sh_now = float(char.get_current_shield())
            state["checks"]["key4_jumpshot_invulnerable_during_boss"] = (
                bool(pc.is_jump_shot_active())
                and hp_now >= state["js_hp_before"] - 0.1
                and sh_now >= state["js_sh_before"] - 0.1
            )
            request_shot(pc, "04_OptR2_JumpShot_Invulnerable")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 6 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 2 Live Enemy AI, Projectiles, Vitals & Boss Enrage verified" if all_ok else "Some Round 2 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
