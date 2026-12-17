param(
    [string]$NcsBase = 'C:\ncs\v3.4.3',
    [string]$ToolchainBase = 'C:\ncs\toolchains\5f5ef0cea0',
    [string]$BuildDir = (Join-Path $PSScriptRoot '..\..\..\..\gccout\e_badge\build'),
    [string]$Board = 'nrf54lm20dk/nrf54lm20b/cpuapp',
    [switch]$Pristine
)
$ErrorActionPreference = 'Stop'
$BuildDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDir)
$westArgs = @('build', '--no-sysbuild', '-s', $PSScriptRoot, '-d', $BuildDir, '-b', $Board)
if ($Pristine) { $westArgs += '--pristine=always' }
& "$PSScriptRoot\invoke-west.ps1" -NcsBase $NcsBase -ToolchainBase $ToolchainBase -WestArgs $westArgs
exit $LASTEXITCODE
