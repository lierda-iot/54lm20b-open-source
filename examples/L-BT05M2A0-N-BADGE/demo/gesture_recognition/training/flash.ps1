param(
    [Parameter(Mandatory = $true)][string]$SerialNumber,
    [string]$NcsBase = 'C:\ncs\v3.4.0',
    [string]$ToolchainBase = 'C:\ncs\toolchains\dcbdc366a1',
    [string]$BuildDir = ([IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\..\gccout\badge_gesture_training')))
)

& (Join-Path $PSScriptRoot '..\..\cat1_ppp_websocket\flash.ps1') -SerialNumber $SerialNumber -NcsBase $NcsBase -ToolchainBase $ToolchainBase -BuildDir $BuildDir
exit $LASTEXITCODE
