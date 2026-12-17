param(
    [string]$NcsBase = 'C:\ncs\v3.4.0',
    [string]$ToolchainBase = 'C:\ncs\toolchains\dcbdc366a1',
    [string]$BuildDir = ([IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\..\gccout\badge_gesture_training')))
)

$ErrorActionPreference = 'Stop'
$toolchainEnvironment = Get-Content -LiteralPath (Join-Path $ToolchainBase 'environment.json') -Raw | ConvertFrom-Json
foreach ($entry in $toolchainEnvironment.env_vars) {
    $value = if ($entry.type -eq 'relative_paths') {
        ($entry.values | ForEach-Object { Join-Path $ToolchainBase $_ }) -join ';'
    } else { $entry.value }
    if ($entry.existing_value_treatment -eq 'prepend_to') {
        $existing = [Environment]::GetEnvironmentVariable($entry.key, 'Process')
        if ($existing) { $value += ';' + $existing }
    }
    [Environment]::SetEnvironmentVariable($entry.key, $value, 'Process')
}

$env:ZEPHYR_BASE = Join-Path $NcsBase 'zephyr'
$cmake = Join-Path $ToolchainBase 'opt\bin\cmake.exe'
$python = (Join-Path $ToolchainBase 'opt\bin\python.exe').Replace('\', '/')
$configure = @('-S', $PSScriptRoot, '-B', $BuildDir, '-G', 'Ninja',
    '-DBOARD=nrf54lm20dk/nrf54lm20b/cpuapp', "-DPython3_EXECUTABLE=$python",
    '-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE')
& $cmake @configure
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
