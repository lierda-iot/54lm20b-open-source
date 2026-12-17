param(
    [Parameter(Mandatory = $true)][string]$SerialNumber,
    [string]$NcsBase = 'C:\ncs\v3.4.1',
    [string]$ToolchainBase = 'C:\ncs\toolchains\4f5b6ad6dd',
    [string]$BuildDir = ([IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\..\gccout\badge_gesture_application')))
)

& (Join-Path $PSScriptRoot '..\..\cat1_ppp_websocket\flash.ps1') -SerialNumber $SerialNumber -NcsBase $NcsBase -ToolchainBase $ToolchainBase -BuildDir $BuildDir
exit $LASTEXITCODE
