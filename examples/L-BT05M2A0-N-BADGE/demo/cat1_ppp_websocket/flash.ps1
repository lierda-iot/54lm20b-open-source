param(
    [Parameter(Mandatory=$true)][string]$SerialNumber,
    [string]$NcsBase = 'C:\ncs\v3.4.0',
    [string]$ToolchainBase = 'C:\ncs\toolchains\dcbdc366a1',
    [string]$BuildDir = ([IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\gccout\badge_cat1_ws_usb'))),
    [switch]$ShowRunnerHelp
)
$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath (Join-Path $BuildDir 'zephyr\zephyr.hex'))) { throw '请先构建固件' }
$toolchainEnvironment = Get-Content -LiteralPath (Join-Path $ToolchainBase 'environment.json') -Raw | ConvertFrom-Json
foreach ($entry in $toolchainEnvironment.env_vars) {
    if ($entry.type -eq 'relative_paths') {
        $value = ($entry.values | ForEach-Object { Join-Path $ToolchainBase $_ }) -join ';'
    } else { $value = $entry.value }
    if ($entry.existing_value_treatment -eq 'prepend_to') {
        $existing = [Environment]::GetEnvironmentVariable($entry.key, 'Process')
        if ($existing) { $value += ';' + $existing }
    }
    [Environment]::SetEnvironmentVariable($entry.key, $value, 'Process')
}
$env:ZEPHYR_BASE = Join-Path $NcsBase 'zephyr'
$python = Join-Path $ToolchainBase 'opt\bin\python.exe'
# 与仓库Windows指南/录音例程相同：west+nrfutil，不重建；每轮明确全片擦除。
$arguments = @('-m','west','flash','--no-rebuild','-d',$BuildDir,'-r','nrfutil')
if ($ShowRunnerHelp) { $arguments += '-H' }
else { $arguments += @('--dev-id',$SerialNumber,'--erase','--reset') }
Push-Location -LiteralPath $NcsBase
try { & $python @arguments; $result = $LASTEXITCODE }
finally { Pop-Location }
exit $result
