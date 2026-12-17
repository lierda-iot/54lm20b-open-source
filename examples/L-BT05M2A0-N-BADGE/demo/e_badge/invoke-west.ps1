param(
    [string]$NcsBase,
    [string]$ToolchainBase,
    [string[]]$WestArgs
)
$ErrorActionPreference = 'Stop'
$NcsBase = (Resolve-Path -LiteralPath $NcsBase).Path
$ToolchainBase = (Resolve-Path -LiteralPath $ToolchainBase).Path
$python = Join-Path $ToolchainBase 'opt\bin\python.exe'
$envFile = Join-Path $ToolchainBase 'environment.json'
$toolchain = Get-Content -LiteralPath $envFile -Raw | ConvertFrom-Json

# Limit the selected Nordic toolchain environment to this west invocation.
$previous = @{ ZEPHYR_BASE = $env:ZEPHYR_BASE }
# west computes relative source paths on Windows. Stay on the app drive
# and let ZEPHYR_BASE locate the NCS workspace on its own drive.
Push-Location -LiteralPath $PSScriptRoot
try {
    foreach ($entry in $toolchain.env_vars) {
        $previous[$entry.key] = [Environment]::GetEnvironmentVariable($entry.key, 'Process')
        if ($entry.type -eq 'relative_paths') {
            $value = ($entry.values | ForEach-Object { Join-Path $ToolchainBase $_ }) -join ';'
        } else {
            $value = $entry.value
        }
        if ($entry.existing_value_treatment -eq 'prepend_to' -and $previous[$entry.key]) {
            $value += ';' + $previous[$entry.key]
        }
        [Environment]::SetEnvironmentVariable($entry.key, $value, 'Process')
    }
    $env:ZEPHYR_BASE = Join-Path $NcsBase 'zephyr'
    & $python -m west @WestArgs
    $result = $LASTEXITCODE
} finally {
    Pop-Location
    foreach ($key in $previous.Keys) {
        [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process')
    }
}
exit $result
