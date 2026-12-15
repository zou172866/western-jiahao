"""Sequential full-regression runner for Frontier UE 5.9.
Runs every legacy Stage 1-5 & Phase 1-3 PIE verification suite + standalone -JiahaoShotCheck,
clearing each report JSON before execution to guarantee zero stale reads."""
import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(r"E:\kong\kairos-fps-western\unreal18\Frontier")
UE_CMD = Path(r"D:\ue\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
UE_GUI = Path(r"D:\ue\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe")
UPROJECT = ROOT / "Frontier.uproject"
SAVED = ROOT / "Saved" / "Plaza"

SUITES = [
    ("stage1", "test_stage1.py", "stage1_report.json"),
    ("stage2_3", "test_stage2_3.py", "stage2_3_report.json"),
    ("stage4_jiahao", "test_stage4_jiahao.py", "stage4_report.json"),
    ("stage5_atlas", "test_stage5_atlas.py", "stage5_report.json"),
    ("phase1_arsenal", "test_phase1_arsenal.py", "phase1_arsenal_report.json"),
    ("phase2_props", "test_phase2_props.py", "phase2_props_report.json"),
    ("phase3_enemies", "test_phase3_enemies.py", "phase3_enemies_report.json"),
]


def main():
    results = []
    all_ok = True

    for name, script, report_name in SUITES:
        report_file = SAVED / report_name
        if report_file.exists():
            report_file.unlink()
        t0 = time.monotonic()
        cmd = [
            str(UE_CMD),
            str(UPROJECT),
            f"-ExecutePythonScript={ROOT / 'Build' / script}",
            "-unattended",
            "-NoP4",
            "-NoSplash",
            "-NoSound",
            "-NoLiveCoding",
            "-NoAutoSave",
            "-ResX=1280",
            "-ResY=720",
        ]
        proc = subprocess.run(cmd, cwd=str(ROOT), capture_output=True, text=True, timeout=240)
        elapsed = round(time.monotonic() - t0, 1)
        data = None
        if report_file.exists():
            try:
                data = json.loads(report_file.read_text(encoding="utf-8"))
            except Exception as exc:
                data = {"success": False, "summary": f"Invalid JSON: {exc}"}
        passed = bool(proc.returncode == 0 and data and data.get("success") is True)
        if not passed:
            all_ok = False
        entry = {
            "suite": name,
            "passed": passed,
            "exit_code": proc.returncode,
            "elapsed_sec": elapsed,
            "summary": (data or {}).get("summary", "No report written"),
            "failed_checks": [k for k, v in (data or {}).get("checks", {}).items() if not v],
        }
        results.append(entry)
        print(f"[{'PASS' if passed else 'FAIL'}] {name:16s} ({elapsed:5.1f}s) -> {entry['summary']}"
              + (f" failed={entry['failed_checks']}" if entry['failed_checks'] else ""), flush=True)

    # Standalone Key-4 Jiahao JumpShot check
    t0 = time.monotonic()
    shot_cmd = [
        str(UE_GUI),
        str(UPROJECT),
        "/Game/SaintCity/Maps/L_CopperSun",
        "-game",
        "-windowed",
        "-ResX=1280",
        "-ResY=720",
        "-unattended",
        "-NoSplash",
        "-NoSound",
        "-NoLiveCoding",
        "-NoP4",
        "-JiahaoShotCheck",
        "-log=ShotCheckRegression.log",
    ]
    shot_proc = subprocess.run(shot_cmd, cwd=str(ROOT), timeout=180)
    shot_elapsed = round(time.monotonic() - t0, 1)
    shot_ok = (shot_proc.returncode == 0)
    if not shot_ok:
        all_ok = False
    results.append({
        "suite": "standalone_jiahao",
        "passed": shot_ok,
        "exit_code": shot_proc.returncode,
        "elapsed_sec": shot_elapsed,
        "summary": "Standalone -JiahaoShotCheck passed" if shot_ok else "Standalone -JiahaoShotCheck failed",
        "failed_checks": [],
    })
    print(f"[{'PASS' if shot_ok else 'FAIL'}] {'standalone_jiahao':16s} ({shot_elapsed:5.1f}s)", flush=True)

    summary_path = SAVED / "full_regression_summary.json"
    summary_path.write_text(json.dumps({"all_passed": all_ok, "results": results}, indent=2, ensure_ascii=False), encoding="utf-8")
    sys.exit(0 if all_ok else 1)


if __name__ == "__main__":
    main()
