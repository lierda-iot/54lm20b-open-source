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
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# Keep the Zephyr runner's original image and publish a copy at the build root.
$image = Join-Path $BuildDir 'zephyr.hex'
Copy-Item -LiteralPath (Join-Path $BuildDir 'zephyr\zephyr.hex') -Destination $image
Write-Host "Firmware: $image"
exit 0
