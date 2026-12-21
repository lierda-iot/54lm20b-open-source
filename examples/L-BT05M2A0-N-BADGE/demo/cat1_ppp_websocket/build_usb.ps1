param(
    [string]$NcsBase = 'C:\ncs\v3.4.0',
    [string]$ToolchainBase = 'C:\ncs\toolchains\dcbdc366a1',
    [string]$BuildDir = ([IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\gccout\badge_cat1_ws_usb')))
)

# 兼容旧调用，统一使用 BADGE 默认构建与产物。
& (Join-Path $PSScriptRoot 'build.ps1') @PSBoundParameters
exit $LASTEXITCODE
