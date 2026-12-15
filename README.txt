黄金边疆 | 圣城广场 · 铜日酒馆
Unreal Engine 5.9.0  ·  第 17 版场景漫游

打开
完整解压后双击 Open.cmd，或使用 Unreal Editor 打开 Frontier.uproject。
工程内已有 UE 原生地图 /Game/SaintCity/Maps/L_CopperSun 和编辑好的材质、灯光、天空与雾。
主街入口在世界坐标 (-1750, 0, 163) 厘米，朝向 +X。播放可用自由飞行视角看场景。
Play.cmd 以游戏模式运行。单独的 Windows 漫游版无需编辑器。
首次打开需编译本机着色器，可能等几分钟。可将工程放在短路径下，例如 D:\Frontier。

范围
本版先迁移圣城广场外景，包含酒馆、门廊、街道、街边店铺、植被和远山。
不含室内、原菜单、嘉豪角色、挑战、其他地图与存档。第 16 版保持独立。
广场中央有四道坡和八角罗盘。两侧是青绿色商店与红陶色马厩。回头朝向街尾，可看到双阁楼旅馆。沿街前往酒馆，路边能找到带有星形标志的篷车。
镜头在世界大纲视图的 Frontier/Cameras 分组中。右键 CAM_Compass、CAM_Coach、CAM_Inn、CAM_Stores、CAM_Livery 等，选“驾驶”可查看。

自动化
正常启动选 Open.cmd。Connect.cmd 用于像教程中一样连接 Codex。使用前请先关闭同一个工程的编辑器。
它会在此工程启用已安装的 Unreal MCP、EditorToolset 和 SceneCaptureToolset，启动本机服务，并要求 UE 为 Codex 生成工程内的配置。
在 Codex 中打开本工程目录，按需重载项目配置。普通漫游无需连接。关闭对应编辑器即可结束该服务。
Pack.cmd 重新打包，产物位于 Saved/WindowsBuild。
在 PowerShell 中运行 .\Launch.ps1 -Mode Capture 可复核场景、保存机位图到 Saved/Plaza/Screens。
启动脚本支持 -EngineRoot "D:\ue\UE_5.9"。Build 文件夹内的脚本使用引擎内置 Python 环境。
SourceArt 只用于重建，编辑时以 Content 下的资产为准。生成器不覆盖已有地图。
如需从零构建，在独立空白副本中保留配置、脚本和 SourceArt，将默认地图改回 /Engine/Maps/Entry 后运行 .\Launch.ps1 -Mode Build。
资产来源和授权清单见 SourceArt/Licenses。
Tools/check_bundle.py 可用带 NumPy 和 Pillow 的 Python 3.11 在工程包根目录运行。它检查顶点数据、材质引用、地面分块及三角面数。
Tools/street17.py 记录第 16 版至本版的离线网格生成过程，输入为独立的第 16 版 SourceArt。Tools/street16.py 保留更早的生成过程和公用坐标转换。
Tools/plaza17.py 用于广场与篷车，hotel17.py 用于街尾旅馆，stores17.py 用于两侧店铺。
只在重建原始网格时才需要旧版输入。离线工具更新 SourceArt，编辑器仍会保留已有的同名资产。
直接打开地图、用本版 SourceArt 构建或打包均不需要旧版文件。

参考
https://www.bilibili.com/video/BV1N6y2zBEHj/
https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor
https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python
