# Launch with Windows PowerShell or pwsh. No global software or Codex preferences are changed.
[CmdletBinding()]
param(
    [ValidateSet('Open','Build','Play','Pack','Check','Connect','Capture')][string]$Mode = 'Open',
    [string]$EngineRoot
)
$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot 'Frontier.uproject'
$settings = Join-Path $PSScriptRoot 'Config/DefaultEngine.ini'
$source = Join-Path $PSScriptRoot 'SourceArt/plaza.json'
$runner = Join-Path $PSScriptRoot 'Build/build_plaza.py'
$report = Join-Path $PSScriptRoot 'Saved/Plaza/build.json'
$utf8 = [Text.UTF8Encoding]::new($false)
function Find-FrontierEditor {
    if ($EngineRoot) {
        $roots = @($EngineRoot)
    } else {
        $roots = @($env:UE_ROOT)
        $manifest = Join-Path $env:ProgramData 'Epic/UnrealEngineLauncher/LauncherInstalled.dat'
        if (Test-Path -LiteralPath $manifest) {
            $installed = (Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json).InstallationList
            $roots += @($installed | Where-Object { $_.AppName -like 'UE_5.*' } | Sort-Object AppName -Descending | Select-Object -ExpandProperty InstallLocation)
        }
        $roots += @(Get-ItemProperty 'HKLM:/SOFTWARE/EpicGames/Unreal Engine/5.*' -ErrorAction SilentlyContinue | Sort-Object PSChildName -Descending | Select-Object -ExpandProperty InstalledDirectory -ErrorAction SilentlyContinue)
        $patterns = @('D:/Epic Games/UE_5.*','D:/UE_5.*','D:/*/UE_5.*','D:/*/*/UE_5.*','E:/*/UE_5.*','E:/UE_5.*',
                      "$env:ProgramFiles/Epic Games/UE_5.*","$env:USERPROFILE/Epic Games/UE_5.*")
        $roots += @(Get-ChildItem -Path $patterns -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending | Select-Object -ExpandProperty FullName)
    }
    foreach ($dir in $roots) {
        if (!$dir) { continue }
        $ready = $true
        foreach ($file in @('Build/Build.version','Binaries/Win64/UnrealEditor-Cmd.exe','Binaries/Win64/UnrealEditor.exe',
                             'Binaries/Win64/UnrealEditor-Core.dll','Binaries/Win64/UnrealEditor-Engine.dll',
                             'Plugins/Experimental/PythonScriptPlugin/PythonScriptPlugin.uplugin')) {
            if (!(Test-Path -LiteralPath (Join-Path $dir "Engine/$file"))) { $ready=$false; break }
        }
        if ($ready) {
            $v=Get-Content -LiteralPath (Join-Path $dir 'Engine/Build/Build.version') -Raw -Encoding UTF8 | ConvertFrom-Json
            if ($v.MajorVersion -eq 5 -and $v.MinorVersion -ge 7) { return $dir }
        }
    }
}
function Get-FrontierMap {
    if (Test-Path -LiteralPath $report) {
        $result = Get-Content -LiteralPath $report -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($result.state -eq 'ready') { $level=$result.level }
    }
    if (!$level) {
        $line = Get-Content -LiteralPath $settings -Encoding UTF8 | Where-Object { $_ -like 'GameDefaultMap=/Game/SaintCity/Maps/L_CopperSun*' } | Select-Object -First 1
        if ($line) { $level=$line.Split('=')[1] }
    }
    if ($level -match '^/Game/SaintCity/Maps/L_CopperSun(_[0-9]+)?$') {
        $file = Join-Path $PSScriptRoot ($level.Replace('/Game/','Content/')+'.umap')
        if (Test-Path -LiteralPath $file) { return $level }
    }
}
function Start-FrontierProcess([string]$Exe,[string]$Arguments) {
    $process=Start-Process -FilePath $Exe -WorkingDirectory $PSScriptRoot -ArgumentList $Arguments -Wait -WindowStyle Hidden -PassThru
    if ($process.ExitCode -ne 0) { throw "UE process exited with code $($process.ExitCode). See Saved\Logs." }
}
if (!(Test-Path -LiteralPath $source)) { throw 'SourceArt is missing. Extract the whole project.' }
$scene = Get-Content -LiteralPath $source -Raw -Encoding UTF8 | ConvertFrom-Json
$refs = @('Sky/T_Horizon.png') + @($scene.meshes | ForEach-Object { $_.file }) + @($scene.textures.PSObject.Properties.Value)
foreach ($file in $refs) {
    if (!(Test-Path -LiteralPath (Join-Path $PSScriptRoot "SourceArt/$file"))) { throw "Missing input $file" }
}
Write-Host "$($scene.meshes.Count) meshes | $(@($scene.materials.PSObject.Properties).Count + 1) materials | $(@($scene.textures.PSObject.Properties).Count + 1) textures"
$engine = Find-FrontierEditor
if (!$engine) {
    if ($Mode -eq 'Check') { Write-Host 'Source files ready. UE5 installation not detected yet.'; return }
    throw 'UE 5.7 or later with Editor and Python required. Finish installation first, or pass -EngineRoot "D:\Epic Games\UE_5.9".'
}
$version = Get-Content -LiteralPath (Join-Path $engine 'Engine/Build/Build.version') -Raw -Encoding UTF8 | ConvertFrom-Json
Write-Host "Engine: $engine"
$cli = Join-Path $engine 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$editor = Join-Path $engine 'Engine/Binaries/Win64/UnrealEditor.exe'
$level = Get-FrontierMap
if ($Mode -eq 'Check') { Write-Host "Current level: $level"; return }
$desc=Get-Content -LiteralPath $project -Raw -Encoding UTF8 | ConvertFrom-Json
if (!$level) {
    $desc.EngineAssociation="5.$($version.MinorVersion)"
    [IO.File]::WriteAllText($project,($desc | ConvertTo-Json -Depth 8),$utf8)
    New-Item -Path (Join-Path $PSScriptRoot 'Content') -ItemType Directory -Force | Out-Null
    Write-Host 'Creating level and static assets. First run can spend several minutes compiling shaders.'
    $argsUE = '"{0}" -ExecutePythonScript="{1}" -unattended -NoP4 -nosplash -nosound -RenderOffscreen -NoAutoSave -NoLiveCoding -log=FrontierBuild.log' -f $project,$runner
    Start-FrontierProcess $cli $argsUE
    $level=Get-FrontierMap
    if (!$level) { throw "UE did not verify the level. See $report and Saved\Logs\FrontierBuild.log." }
}
$cfg=[IO.File]::ReadAllText($settings)
$updated=$cfg.Replace('EditorStartupMap=/Engine/Maps/Entry',"EditorStartupMap=$level").Replace('GameDefaultMap=/Engine/Maps/Entry',"GameDefaultMap=$level")
if ($cfg -ne $updated) { [IO.File]::WriteAllText($settings,$updated,$utf8) }
Write-Host "Ready: $level"
if ($Mode -eq 'Build') { return }
if ($Mode -eq 'Capture') {
    $script=Join-Path $PSScriptRoot 'Build/capture.py'
    $when=[DateTime]::UtcNow
    $paramsUE='"{0}" -ExecutePythonScript="{1}" -unattended -NoP4 -NoSplash -NoSound -RenderOffscreen -NoLiveCoding -NoAutoSave -log=FrontierCapture.log' -f $project,$script
    Start-FrontierProcess $cli $paramsUE
    $record=Get-Item -LiteralPath (Join-Path $PSScriptRoot 'Saved/Plaza/capture.json')
    $capture=Get-Content -LiteralPath $record.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($record.LastWriteTimeUtc -lt $when -or $capture.error) { throw "Capture failed $($capture.error)" }
    Write-Host "Images: $($capture.folder)"
    return
}
if ($Mode -eq 'Pack') {
    $out=Join-Path $PSScriptRoot 'Saved/WindowsBuild'
    $uat=Join-Path $engine 'Engine/Build/BatchFiles/RunUAT.bat'
    # Keep Unreal's communication with its local build helpers on the machine.
    $env:NO_PROXY = "localhost,127.0.0.1,::1,[::1]," + $env:NO_PROXY
    & $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development -installed -skipbuildeditor -build -cook "-map=$level" -stage -pak -archive "-archivedirectory=$out" -package -unattended -utf8output
    if ($LASTEXITCODE -ne 0) { throw 'Packaging failed. See Saved\Logs.' }
    return
}
$extra=''
if ($Mode -eq 'Play') { $extra='-game -windowed -ResX=1600 -ResY=900' }
if ($Mode -eq 'Connect') {
    $installedPlugins=@(Get-ChildItem -LiteralPath (Join-Path $engine 'Engine/Plugins') -Filter '*.uplugin' -Recurse | Select-Object -ExpandProperty BaseName)
    if ('ModelContextProtocol' -notin $installedPlugins) { throw 'Unreal MCP plugin unavailable in this installation.' }
    foreach ($name in @('ModelContextProtocol','EditorToolset','SceneCaptureToolset')) {
        if ($name -in $installedPlugins -and $name -notin $desc.Plugins.Name) {
            $desc.Plugins+=@([PSCustomObject]@{Name=$name;Enabled=$true;TargetAllowList=@('Editor')})
        }
    }
    [IO.File]::WriteAllText($project,($desc | ConvertTo-Json -Depth 8),$utf8)
    $extra='-ModelContextProtocolStartServer -ExecCmds="ModelContextProtocol.GenerateClientConfig Codex"'
}
# An interactive editor or game window is only started when the user chooses Open, Connect or Play.
$line='"{0}" {1} {2}' -f $project,$level,$extra
Start-Process -FilePath $editor -WorkingDirectory $PSScriptRoot -ArgumentList $line -WindowStyle Normal
