"""Read the local Unreal session without making any level changes (Windows, Python 3)."""
import json
import os
from pathlib import Path
import subprocess
import sys
from urllib import request

ROOT = Path(__file__).resolve().parent
MAP = "/Game/SaintCity/Maps/L_CopperSun"
URL = "http://127.0.0.1:8000/mcp"


def verify_editor():
    config = json.loads((ROOT / ".agents/mcp_config.json").read_text("utf-8-sig"))
    if config["mcpServers"]["unreal-mcp"]["serverUrl"] != URL:
        raise SystemExit("Unexpected project MCP address. Check .agents/mcp_config.json.")
    script = r"""
$ErrorActionPreference = 'Stop'
$listener = @(Get-NetTCPConnection -LocalPort 8000 -State Listen -ErrorAction SilentlyContinue)
if (!$listener.Count) {exit 2}
$owner = @($listener.OwningProcess | Sort-Object -Unique)
if ($owner.Count -ne 1) {exit 3}
$proc = Get-CimInstance Win32_Process -Filter ("ProcessId=" + $owner[0])
if ($proc.Name -notin @('UnrealEditor.exe','UnrealEditor-Cmd.exe')) {exit 3}
if ($proc.CommandLine.Replace('/','\').IndexOf($env:FRONTIER_PROJECT, [StringComparison]::OrdinalIgnoreCase) -lt 0) {exit 3}
Write-Output $proc.ProcessId
"""
    result = subprocess.run(
        ["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script],
        env=dict(os.environ, FRONTIER_PROJECT=str(ROOT / "Frontier.uproject")),
        stdout=subprocess.PIPE, text=True, timeout=18, check=False,
    )
    if result.returncode == 2:
        raise SystemExit("No local UE MCP listener on 8000. Wait for UE or check ModelContextProtocol.DumpState.")
    if result.returncode != 0:
        raise SystemExit("Cannot confirm the port owner is this Frontier.uproject. No MCP calls made.")
    return int(result.stdout.strip())


def read_scene(pid):
    opener = request.build_opener(request.ProxyHandler({}))
    headers = {"Content-Type": "application/json", "Accept": "application/json, text/event-stream"}
    seq = 0

    def send(method, params=None):
        nonlocal seq
        seq += 1
        data = {"jsonrpc": "2.0", "method": method}
        if not method.startswith("notifications/"):
            data["id"] = seq
        if params is not None:
            data["params"] = params
        req = request.Request(URL, data=json.dumps(data).encode(), headers=headers)
        with opener.open(req, timeout=12) as res:
            if res.getheader("Mcp-Session-Id"):
                headers["Mcp-Session-Id"] = res.getheader("Mcp-Session-Id")
            if "id" not in data:
                return
            if res.getheader("Content-Type", "").startswith("text/event-stream"):
                raw = next((s[5:].strip() for s in res if s.startswith(b"data:")), b"")
            else:
                raw = res.read()
        reply = json.loads(raw)
        if "error" in reply or reply.get("id") != seq:
            raise RuntimeError("MCP request failed for " + method)
        return reply["result"]

    def read(group, name, **args):
        result = send("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": "EditorToolset." + group + "Toolset",
            "tool_name": name, "arguments": args,
        }})
        if result.get("isError"):
            raise RuntimeError("Unreal could not execute " + name)
        value = result.get("structuredContent")
        if value is None:
            value = json.loads(result["content"][0]["text"])
        return value

    init = send("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                               "clientInfo": {"name": "FrontierReadOnly", "version": "1.0"}})
    headers["MCP-Protocol-Version"] = init["protocolVersion"]
    send("notifications/initialized")
    level = read("Level", "GetCurrentLevel")["returnValue"]
    if level != MAP:
        raise SystemExit("A different level is open: " + str(level))
    actors = read("EditorApp", "GetSelectedActors")["returnValue"] or []
    sample = []
    for actor in actors[:8]:
        name = read("Actor", "GetLabel", actor=actor)["returnValue"]
        kind = read("Object", "GetClass", instance=actor)["returnValue"]
        sample.append({"label": name, "class": kind["refPath"]})
    return {"client": "independent-read-only", "editorPid": pid,
            "project": str(ROOT / "Frontier.uproject"), "level": level,
            "selectedCount": len(actors), "firstEight": sample}


if __name__ == "__main__":
    try:
        print(json.dumps(read_scene(verify_editor()), indent=2, ensure_ascii=False))
    except (OSError, ValueError, KeyError, RuntimeError, TypeError, subprocess.SubprocessError) as exc:
        sys.exit("UE readback failed: " + str(exc))
