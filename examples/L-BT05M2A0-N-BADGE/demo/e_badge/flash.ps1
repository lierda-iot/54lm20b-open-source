[CmdletBinding(DefaultParameterSetName = 'Flash')]
param(
    [Parameter(Mandatory, ParameterSetName = 'Flash', Position = 0)]
    [ValidatePattern('^[0-9]+$')]
    [string]$SerialNumber,
    [string]$NcsBase = 'C:\ncs\v3.4.3',
    [string]$ToolchainBase = 'C:\ncs\toolchains\5f5ef0cea0',
    [string]$BuildDir,
    [Parameter(Mandatory, ParameterSetName = 'Help')]
    [switch]$ShowRunnerHelp,
    [Parameter(ParameterSetName = 'Flash')]
    [switch]$Erase,
    [Parameter(ParameterSetName = 'Flash')]
    [switch]$DryRun
)
$ErrorActionPreference = 'Stop'
if (!$BuildDir) {
    $BuildDir = Join-Path $PSScriptRoot '..\..\..\..\gccout\e_badge\build'
}
$BuildDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDir)
foreach ($file in 'CMakeCache.txt', 'zephyr\runners.yaml', 'zephyr\zephyr.hex') {
    if (!(Test-Path -LiteralPath (Join-Path $BuildDir $file) -PathType Leaf)) {
        throw "Missing $file in $BuildDir. Run build.ps1 first."
    }
}
$cache = Join-Path $BuildDir 'CMakeCache.txt'
if (!(Select-String -LiteralPath $cache -Pattern '^CMAKE_PROJECT_NAME:STATIC=e_badge$' -Quiet)) {
    throw "Build directory does not contain an e_badge build: $BuildDir"
}
$westArgs = @('flash', '--no-rebuild', '-d', $BuildDir, '-r', 'nrfutil')
if ($PSCmdlet.ParameterSetName -eq 'Help') {
    $westArgs += '--context'
} else {
    $westArgs += @('--dev-id', $SerialNumber, '--reset')
    if ($Erase) { $westArgs += '--erase' }
    if ($DryRun) {
        Write-Host "Image: $BuildDir\zephyr\zephyr.hex"
        Write-Host "west $($westArgs -join ' ')"
        exit 0
    }
}
& "$PSScriptRoot\invoke-west.ps1" -NcsBase $NcsBase -ToolchainBase $ToolchainBase -WestArgs $westArgs
exit $LASTEXITCODE
