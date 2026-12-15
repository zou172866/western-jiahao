# 嘉豪投篮

实装在 `Frontier` 模块的 `AFrontierJumpShot` 和 `AFrontierPlayerController`。在铜日酒馆地图的主菜单按数字 4 进入广场。站在地面上按 4 可反复播放。F6 形象展示保留原有按键。

动作使用工程内的嘉豪骨骼网格。游戏从 `Content/Frontier/Emotes` 读取 60 Hz 蒙皮变换、瓶子轨迹和网格。打包设置将该目录作为 NonUFS 文件复制。模型与原始动作都使用 16 根骨骼。瓶身文字用顶点色近似。

替换动作前可从工程根目录运行以下命令检查两个二进制文件是否和源 GLB 一致。需要 NumPy、SciPy 和 Pillow。去掉 `--check` 可重新生成。

```powershell
python Build/bake_jump_shot.py $ShotGlb --check
```

在独立 Development 包的 Windows 目录运行回归检查。测试通过游戏内部按键事件检查开场、转身、投篮、复位、重播、取消、挑战与 F6 形象展示。结果写入日志，关键帧位于 `Frontier/Saved/ShotCheck`。

```powershell
.\Frontier.exe -unattended -JiahaoShotCheck -windowed -ResX=1600 -ResY=900 -nosound
```
