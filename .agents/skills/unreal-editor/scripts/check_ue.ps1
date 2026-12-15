[CmdletBinding()]
param(
    [string]$EngineRoot = 'D:\ue\UE_5.9',
    [string]$Project
)
$ErrorActionPreference = 'Stop'
$engine = Join-Path $EngineRoot 'Engine'
$versionFile = Join-Path $engine 'Build/Build.version'
if (-not (Test-Path -LiteralPath $versionFile -PathType Leaf)) {
    throw "Engine/Build/Build.version not found. Set -EngineRoot to the UE installation folder."
}
$version = Get-Content -LiteralPath $versionFile -Raw -Encoding UTF8 | ConvertFrom-Json
$descriptor = $null
if ($Project) {
    $file = Get-Item -LiteralPath $Project
    if ($file.PSIsContainer -or $file.Extension -ne '.uproject') { throw 'Expected a .uproject file.' }
    $descriptor = Get-Content -LiteralPath $file.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
}
$tools = [ordered]@{
    GUI = 'Binaries/Win64/UnrealEditor.exe'
    Batch = 'Binaries/Win64/UnrealEditor-Cmd.exe'
}
$plugins = [ordered]@{
    ModelContextProtocol = 'Experimental/ModelContextProtocol'
    EditorToolset = 'Experimental/Toolsets/EditorToolset'
    SceneCaptureToolset = 'Experimental/Toolsets/SceneCaptureToolset'
    PythonScriptPlugin = 'Experimental/PythonScriptPlugin'
    EditorScriptingUtilities = 'Editor/EditorScriptingUtilities'
    GeometryScripting = 'Runtime/GeometryScripting'
}
$found = [ordered]@{}
foreach ($item in $tools.GetEnumerator()) {
    $found[$item.Key] = Test-Path -LiteralPath (Join-Path $engine $item.Value) -PathType Leaf
}
$checks = foreach ($p in $plugins.GetEnumerator()) {
    $path = Join-Path $engine ("Plugins/{0}/{1}.uplugin" -f $p.Value,$p.Key)
    $value = 'not checked'
    if ($descriptor) {
        $value = 'not declared'
        $entry = @($descriptor.Plugins | Where-Object { $_.Name -eq $p.Key })
        if ($entry.Count -gt 0) { $value = [string]$entry[0].Enabled }
    }
    [pscustomobject]@{Plugin=$p.Key; FileExists=(Test-Path -LiteralPath $path -PathType Leaf); ProjectDeclaration=$value}
}
$result = [ordered]@{
    EngineRoot = $EngineRoot
    Version = '{0}.{1}.{2}' -f $version.MajorVersion,$version.MinorVersion,$version.PatchVersion
    Editors = $found
    Plugins = $checks
    Connection = 'not tested'
}
if ($descriptor) {
    $result['Project'] = $file.Name
    $result['EngineAssociation'] = $descriptor.EngineAssociation
    $result['HasProjectConfig'] = Test-Path -LiteralPath (Join-Path $file.DirectoryName '.codex/config.toml') -PathType Leaf
}
$result | ConvertTo-Json -Depth 5
