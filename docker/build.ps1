# Windows host version of docker/build.sh (Docker Desktop with the WSL 2 backend, works on Windows Home).
#
# usage: docker\build.ps1 <arch|release|windows> [-Game DIR] [-Name EXE] [-RebuildImage] [-Shell]
#   windows  Windows release: static .exe, cross-compiled with clang-cl
#   release  Linux release: static game for any distro with glibc >= 2.31
#   arch     Arch dev environment (the result only runs on Linux)
#
# Build trees live in a Docker volume (much faster than building on the Windows drive),
# only the exported game is written back to <game>\export\<platform>.
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('arch', 'release', 'windows')]
    [string]$Target,
    [string]$Game = "",
    [string]$Name = "",
    [switch]$RebuildImage,
    [switch]$Shell
)

$ErrorActionPreference = 'Stop'

$engine = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$image = "raphengine2-build:$Target"

docker image inspect $image *> $null
if ($RebuildImage -or $LASTEXITCODE -ne 0) {
    docker build -t $image -f (Join-Path $engine "docker\$Target.Dockerfile") (Join-Path $engine 'docker')
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$dockerArgs = @(
    'run', '--rm',
    '-v', "${engine}:/src/engine",
    '-v', "raphengine2-build-${Target}:/build",
    '-e', 'BUILD_ROOT=/build',
    '-w', '/src/engine'
)
if ($Game) {
    $gamePath = (Resolve-Path $Game).Path
    if (-not $Name) { $Name = Split-Path $gamePath -Leaf }
    $dockerArgs += @('-v', "${gamePath}:/src/game", '-e', 'GAME_DIR=/src/game')
}
if ($Name) {
    $dockerArgs += @('-e', "GAME_EXE=$Name")
}

if ($Shell) {
    docker @dockerArgs -it $image bash
    exit $LASTEXITCODE
}

docker @dockerArgs $image bash /src/engine/docker/inner-build.sh $Target /src/engine
exit $LASTEXITCODE
