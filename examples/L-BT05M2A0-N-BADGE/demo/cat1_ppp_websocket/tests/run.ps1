$ErrorActionPreference = 'Stop'
$appDir = Split-Path $PSScriptRoot -Parent
$outputDir = Join-Path $appDir 'build-host'
New-Item -ItemType Directory -Path $outputDir -Force | Out-Null
$compiler = (Get-Command clang -ErrorAction Stop).Source
$usbTest = Join-Path $outputDir 'usb_log_test.exe'
& $compiler -std=c11 -Wall -Wextra -Werror -I (Join-Path $appDir 'src') (Join-Path $PSScriptRoot 'usb_log_test.c') -o $usbTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $usbTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$pmicTest = Join-Path $outputDir 'pmic_test.exe'
& $compiler -std=c11 -Wall -Wextra -Werror -DCONFIG_BADGE_MODEM_POWER_CONTROL=1 -I (Join-Path $appDir 'src') (Join-Path $PSScriptRoot 'pmic_test.c') -o $pmicTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $pmicTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$resetTest = Join-Path $outputDir 'reset_test.exe'
& $compiler -std=c11 -Wall -Wextra -Werror -I (Join-Path $appDir 'src') (Join-Path $PSScriptRoot 'reset_test.c') -o $resetTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $resetTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$configDefines = @(Get-Content -LiteralPath (Join-Path $appDir 'prj.conf') |
    Where-Object { $_ -match '^CONFIG_(CLOCK_CONTROL_NRF_K32SRC_RC|NRF_GRTC_TIMER_SOURCE_LFLPRC|WEBSOCKET_CLIENT|PSA_WANT_ALG_SHA_1)=y$' } |
    ForEach-Object { '-D' + ($_ -split '=')[0] + '=1' })
$clockTest = Join-Path $outputDir 'clock_config_test.exe'
& $compiler -std=c11 -Wall -Wextra -Werror -I (Join-Path $appDir 'src') @configDefines `
    (Join-Path $PSScriptRoot 'clock_config_test.c') -o $clockTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $clockTest
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Output 'PASS: BADGE 低频时钟与 WebSocket 握手依赖配置'
& $compiler -std=c11 -Wall -Wextra -Werror -I (Join-Path $appDir 'src') `
    (Join-Path $PSScriptRoot 'session_test.c') (Join-Path $appDir 'src\session.c') `
    -o (Join-Path $outputDir 'session_test.exe')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& (Join-Path $outputDir 'session_test.exe')
exit $LASTEXITCODE
