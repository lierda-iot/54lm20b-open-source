# Build the desktop importer using the project-local Python environment.
$ErrorActionPreference = 'Stop'
$appDir = Split-Path -Parent $PSScriptRoot
$python = Join-Path $appDir '.venv\Scripts\python.exe'
$dist = Join-Path $PSScriptRoot 'studio'
$output = [IO.Path]::GetFullPath((Join-Path $appDir '..\..\..\..\gccout\e_badge\studio'))
if (!(Test-Path -LiteralPath $python)) { throw 'Create the e_badge .venv first (see README.md).' }
New-Item -ItemType Directory -Path $output -Force | Out-Null
Push-Location -LiteralPath $appDir
try {
    $icon = Join-Path $output 'album.png'
    & $python -c "import sys; from PySide6.QtGui import QGuiApplication, QIcon; app = QGuiApplication(['icon', '-platform', 'offscreen']); sys.exit(not QIcon('assets/icons/svg/day/apps/01-album.svg').pixmap(256,256).save(sys.argv[1]))" $icon
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    $options = @(
        '--noconfirm', '--onefile', '--windowed', '--name', 'BadgeStudio', '--icon', $icon,
        '--distpath', $dist, '--workpath', (Join-Path $output 'work'), '--specpath', $output,
        '--paths', (Resolve-Path '../music_player/tools').Path,
        '--add-data', "$appDir/tools/studio.qss:tools",
        '--add-data', "$appDir/assets/icons/svg/day/apps/01-album.svg:assets/icons/svg/day/apps",
        '--add-data', "$appDir/assets/icons/svg/day/apps/08-music.svg:assets/icons/svg/day/apps",
        '--collect-all', 'imageio_ffmpeg', '--hidden-import', 'PySide6.QtSvg',
        '--hidden-import', 'album_delta', '--hidden-import', 'upload_mp3',
        'tools/badge_studio.py'
    )
    & $python -m PyInstaller @options
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
