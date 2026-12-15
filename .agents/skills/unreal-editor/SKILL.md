---
name: unreal-editor
description: 用 Google Antigravity 通过 Unreal MCP 操作 Unreal Editor 5.9。适用于连接 UE、读取选中对象、布置关卡、建模、灯光、视口截图与场景验收。只要教程或检查时不执行编辑。
---

# 通过 Unreal MCP 操作虚幻引擎

以本次用户指定的工程和任务为准。不要自动沿用任何其他工程的场景、路径或资产。

## 定位工程

- 先确定当前工作区的目标 `.uproject`。没有工程时，说明创建空白工程或打开现有工程的方法。多个候选且意图不明时，让用户选定。
- 本机可先检查 `D:\ue\UE_5.9`。技能目录的 `scripts/check_ue.ps1` 支持 `-EngineRoot` 和 `-Project`。只检查文件、版本及项目声明，不能证明 MCP 在线。
- 优先复用已打开的目标编辑器。只做连接检查时不写配置、不改关卡。需要配置时按用户授权处理，保留原有服务器和其他项目设置。

## 验证实时操作

1. 检查工作区 `.agents/mcp_config.json` 是否包含 `mcpServers` 下的 `unreal-mcp`，其 `serverUrl` 必须与目标 UE 实例的本机地址一致。默认地址是 `http://127.0.0.1:8000/mcp`。不要输出其他服务器的地址、请求头或凭据。
2. UE 编辑器需启用 Unreal MCP 和所需工具集。可在输出日志的 Cmd 使用 `ModelContextProtocol.DumpState` 核对状态。没有服务时指导用户在 UE 中使用 `ModelContextProtocol.StartServer`。Antigravity 重新加载服务器后再发现工具。
3. 遵循本次实际列出的工具名称及参数。若只有元工具，先 `list_toolsets`，再用 `describe_toolsets`、`describe_tools` 找到读取关卡或选中 Actor 的工具，例如 `GetSelectedActors`，最后用 `call_tool` 调用。未发现 MCP 工具时诚实报告未连接。
4. 先读回目标关卡和选中对象，核对可查到的工程信息。多实例时用切换选中对象的方式排除连错实例。不能确认目标时不做写入。已授权的纯检查到此结束。

## 执行和复核

- 需要建模时使用 UE 厘米单位、Z 轴向上。按任务先确认轮廓、尺寸与视角，再处理材质和光照。新增对象使用可追踪的名称，避免重复创建。
- 改动之前记录已有对象的状态，优先使用可撤销编辑，保留用户未保存的内容。对有并发编辑风险的关卡避免让多个代理同时写入。
- 执行后读取对象名称、数量、位置和尺寸。场景任务尽量对照同机位截图，运行效果用 Play in Editor 单独验证。按用户要求保存，交付时写明修改、证据、是否保存和未验证项。
- 如需独立检查 UE Python，可以在启用 Python Editor Script Plugin 和 Editor Scripting Utilities 的编辑器里运行 `scripts/inspect_level.py`。该脚本只读，日志标记为 `ANTIGRAVITY_UE_READBACK`。它不证明 Antigravity 已通过 MCP 连通。
