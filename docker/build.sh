#!/usr/bin/env bash
# Builds RaphEngine2, and optionally a game using it, inside a pinned container.
#
# usage: docker/build.sh <target> [options]
#   targets:
#     arch          same environment as the Arch dev machine (shared engine, like compile.sh)
#     release       Linux release: static game for any distro with glibc >= 2.31
#     windows       Windows release: static .exe, cross-compiled with clang-cl
#     check-arch    compares this machine's pacman versions with the arch image
#   options:
#     --game DIR        also build this game (installed engine for arch, static engine otherwise)
#     --name EXE        game executable target name (default: game dir name)
#     --rebuild-image   rebuild the image even if it exists
#     --shell           open a shell in the container instead of building
set -euo pipefail

engine="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

usage() {
    sed -n '2,14p' "$0" | sed 's/^# \{0,1\}//'
    exit 1
}

target="${1:-}"
[ $# -gt 0 ] && shift

game=""
exe=""
rebuild=0
shell=0
while [ $# -gt 0 ]; do
    case "$1" in
        --game) game="$(cd "$2" && pwd)"; shift 2 ;;
        --name) exe="$2"; shift 2 ;;
        --rebuild-image) rebuild=1; shift ;;
        --shell) shell=1; shift ;;
        *) echo "unknown option: $1" >&2; usage ;;
    esac
done

image_target="$target"
case "$target" in
    arch|release|windows) ;;
    check-arch) image_target=arch ;;
    *) usage ;;
esac

if [ "$target" = check-arch ] && ! command -v pacman > /dev/null; then
    echo "pacman not found: run this on the Arch machine" >&2
    exit 1
fi

image="raphengine2-build:$image_target"
if [ "$rebuild" = 1 ] || ! docker image inspect "$image" > /dev/null 2>&1; then
    docker build -t "$image" -f "$engine/docker/$image_target.Dockerfile" "$engine/docker"
fi

packages="gcc cmake glm glfw freetype2 assimp onetbb mesa python"
if [ "$target" = check-arch ]; then
    # shellcheck disable=SC2086
    diff <(pacman -Q $packages) <(docker run --rm "$image" pacman -Q $packages) \
        && echo "arch image matches this machine"
    exit $?
fi

# Repos are mounted at the same path as on the host, so paths in
# compile_commands.json and in the installed CMake config stay valid
run_args=(--rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$engine:$engine" -w "$engine")
if [ -n "$game" ]; then
    run_args+=(-v "$game:$game" -e GAME_DIR="$game")
fi
if [ -n "$exe" ]; then
    run_args+=(-e GAME_EXE="$exe")
fi

if [ "$shell" = 1 ]; then
    exec docker run -it "${run_args[@]}" "$image" bash
fi

if [ -t 1 ]; then
    run_args+=(-t)
fi
exec docker run "${run_args[@]}" "$image" bash "$engine/docker/inner-build.sh" "$target" "$engine"
