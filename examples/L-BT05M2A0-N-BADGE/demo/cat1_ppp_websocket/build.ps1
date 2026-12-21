param(
    [string]$NcsBase = 'C:\ncs\v3.4.0',
    [string]$ToolchainBase = 'C:\ncs\toolchains\dcbdc366a1',
    [string]$BuildDir = ([IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\gccout\badge_cat1_ws_usb'))),
    [string]$Board = 'nrf54lm20dk/nrf54lm20b/cpuapp',
    [switch]$ReferenceDk
)
$ErrorActionPreference = 'Stop'
if ($ReferenceDk -and !$PSBoundParameters.ContainsKey('BuildDir')) {
    $BuildDir = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\gccout\badge_cat1_ws_dk'))
}
$envFile = Join-Path $ToolchainBase 'environment.json'
if (!(Test-Path -LiteralPath $envFile)) { throw "缺少工具链环境: $envFile" }
$toolchainEnvironment = Get-Content -LiteralPath $envFile -Raw | ConvertFrom-Json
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
$cmake = Join-Path $ToolchainBase 'opt\bin\cmake.exe'
$python = (Join-Path $ToolchainBase 'opt\bin\python.exe').Replace('\', '/')
$profileArgs = @()
if ($ReferenceDk) {
    $profileArgs += '-DEXTRA_CONF_FILE=reference_dk.conf'
    $profileArgs += '-DEXTRA_DTC_OVERLAY_FILE=boards/reference_dk.overlay'
}
& $cmake -S $PSScriptRoot -B $BuildDir -G Ninja "-DBOARD=$Board" "-DPython3_EXECUTABLE=$python" @profileArgs '-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE'
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$ninjaFile = Join-Path $BuildDir 'build.ninja'
$rules = [IO.File]::ReadAllText($ninjaFile)
$versionScript = ' -P (?=(?:"[^"\r\n]*|[^ \r\n"]*)[/\\](?:gen_version_h|gen_commit_h)\.cmake(?=[" \r\n]|$))'
$isolated = [regex]::Replace($rules, '(?<!-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE)' + $versionScript, ' -DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE -P ')
$isolated = [regex]::Replace($isolated, '(?m)^build [^\r\n]*?/ncs_commit\.h[^\r\n]*?CUSTOM_COMMAND[^\r\n]*', {
    param($line)
    [regex]::Replace($line.Value, ' \S*/"\.git"(?:/index)?(?= |\r?$)', '')
})
if ($isolated -ne $rules) {
    [IO.File]::WriteAllText($ninjaFile, $isolated, [Text.UTF8Encoding]::new($false))
}

& $cmake --build $BuildDir --parallel 8
exit $LASTEXITCODE
