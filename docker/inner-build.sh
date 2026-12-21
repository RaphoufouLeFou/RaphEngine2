#!/usr/bin/env bash
# Runs inside a build container, called by docker/build.sh or docker/build.ps1
# usage: inner-build.sh <arch|release|windows> <engine dir>
# env:   GAME_DIR   game to build against the engine (optional)
#        GAME_EXE   game executable target name (default: game dir name)
#        BUILD_ROOT where build trees go (default: build/ of each repo)
set -euo pipefail

target="$1"
engine="$2"
game="${GAME_DIR:-}"
exe="${GAME_EXE:-}"
jobs="$(nproc)"

if [ -n "$game" ] && [ -z "$exe" ]; then
    exe="$(basename "$game")"
fi

build_dir() {
    if [ -n "${BUILD_ROOT:-}" ]; then
        echo "$BUILD_ROOT/$1-docker-$target"
    else
        echo "$2/build/docker-$target"
    fi
}

cd "$engine"
python3 shaderUtils.py

case "$target" in
arch)
    # Same steps as compile.sh, installed in the build tree instead of /usr/local
    out="$(build_dir engine "$engine")"
    # $ORIGIN is meant literally, the loader expands it
    # shellcheck disable=SC2016
    cmake -S "$engine" -B "$out" \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DCMAKE_INSTALL_PREFIX="$out/install" \
        -DCMAKE_INSTALL_RPATH='$ORIGIN'
    cmake --build "$out" -j"$jobs"
    cmake --install "$out"

    if [ -n "$game" ]; then
        # Same as the game's build.sh: no build type, ASan from its CMakeLists default
        game_out="$(build_dir game "$game")"
        cmake -S "$game" -B "$game_out" -DCMAKE_PREFIX_PATH="$out/install"
        cmake --build "$game_out" -j"$jobs"
        echo "Built $game_out/$exe"
    fi
    ;;

release|windows)
    if [ "$target" = release ]; then
        toolchain=/usr/share/steamrt/cmake/gcc-14.cmake
        generator="Unix Makefiles"
        extra=()
        platform=linux
        exe_file="$exe"
    else
        toolchain="$engine/cmake/toolchains/clang-cl-xwin.cmake"
        generator=Ninja
        # CMP0091 NEW: dependencies with an old cmake_minimum_required (freetype, glew, assimp)
        # would otherwise ignore the runtime choice and mix /MD with /MT
        extra=(-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DCMAKE_POLICY_DEFAULT_CMP0091=NEW)
        platform=windows
        exe_file="$exe.exe"
    fi

    if [ -z "$game" ]; then
        # Engine alone: checks that the static engine builds
        out="$(build_dir engine "$engine")"
        cmake -S "$engine" -B "$out" -G "$generator" --toolchain "$toolchain" \
            -DCMAKE_BUILD_TYPE=Release -DRAPHENGINE2_STATIC=ON "${extra[@]}"
        cmake --build "$out" -j"$jobs"
        exit 0
    fi

    # Game and engine in one build tree, engine linked statically
    out="$(build_dir game "$game")"
    cmake -S "$game" -B "$out" -G "$generator" --toolchain "$toolchain" \
        -DCMAKE_BUILD_TYPE=Release \
        -DRAPHENGINE2_SOURCE_DIR="$engine" \
        -DRAPHENGINE2_STATIC=ON \
        "${extra[@]}"
    cmake --build "$out" -j"$jobs"

    dist="$game/export/$platform"
    rm -rf "$dist"
    mkdir -p "$dist"
    if [ "$target" = release ]; then
        strip -o "$dist/$exe_file" "$out/$exe_file"
    else
        cp "$out/$exe_file" "$dist/"
    fi
    # export.list in the game repo: one file or folder per line, relative to the game root.
    # Without it, only assets/ is exported.
    if [ -f "$game/export.list" ]; then
        while IFS= read -r entry || [ -n "$entry" ]; do
            entry="${entry%%#*}"
            entry="${entry//$'\r'/}"
            entry="${entry#"${entry%%[![:space:]]*}"}"
            entry="${entry%"${entry##*[![:space:]]}"}"
            [ -z "$entry" ] && continue
            if [ ! -e "$game/$entry" ]; then
                echo "export.list: $entry not found" >&2
                exit 1
            fi
            mkdir -p "$dist/$(dirname "$entry")"
            cp -R "$game/$entry" "$dist/$entry"
        done < "$game/export.list"
    elif [ -d "$game/assets" ]; then
        cp -R "$game/assets" "$dist/assets"
    fi
    echo "Exported to $dist"
    ;;

*)
    echo "unknown target: $target" >&2
    exit 1
    ;;
esac
