# Docker builds

Three pinned build environments. Only Docker is needed on the host.
On Windows, Docker Desktop with the WSL 2 backend is enough (Windows Home works).

| Target    | Image                                   | Result |
|-----------|-----------------------------------------|--------|
| `arch`    | Arch Linux, frozen on the 2026-08-18 Arch Linux Archive snapshot | Same build as `compile.sh` on the dev machine: shared engine in `build/docker-arch/install` |
| `release` | Valve's Steam Runtime 3 "sniper" SDK, GCC 14 | Static Linux game, runs on any distro with glibc >= 2.31 and on Steam Deck |
| `windows` | Ubuntu + clang-cl + MSVC CRT/Windows SDK (xwin) | Static Windows `.exe`, MSVC ABI, no redistributable needed |

## Engine only

```sh
docker/build.sh arch          # Linux host
docker/build.sh release       # checks that the static engine builds
docker\build.ps1 windows      # Windows host (PowerShell)
```

## With a game

From the game repo (engine expected in `../RaphEngine2`, or set `RAPHENGINE2_DIR`):

```sh
./docker-build.sh arch        # build/docker-arch/ProjetSki, linked to the engine built in the arch image
./docker-build.sh release     # export/linux/ProjetSki + assets
.\docker-build.ps1 windows    # export\windows\ProjetSki.exe + assets
```

Release builds compile the engine from source inside the game's build tree
(`RAPHENGINE2_SOURCE_DIR` + `RAPHENGINE2_STATIC=ON`): engine, dependencies and C++ runtime
are linked into one executable. Only system libraries remain dynamic
(glibc, the GPU driver through libGL/libEGL, X11/Wayland; Windows system DLLs and opengl32).

## Options

```
--game DIR        build this game too
--name EXE        game executable target name
--rebuild-image   rebuild the image (after changing a pinned version)
--shell           open a shell in the image instead of building
```

`docker/build.sh check-arch` compares this machine's `pacman -Q` versions with the arch image.

## What is pinned where

| What | Where |
|------|-------|
| Arch packages | `ARCH_SNAPSHOT` in `arch.Dockerfile` (bump it after a `pacman -Syu` to follow the machine) |
| Steam Runtime SDK | `SNIPER_VERSION` in `release.Dockerfile` |
| LLVM, xwin, Windows SDK/CRT | `ARG`s in `windows.Dockerfile` (SDK/CRT default to the newest in the VS 2022 manifest) |
| Fetched libraries | tags in `CMakeLists.txt` (static builds: GLFW 3.4, Assimp v6.0.5, oneTBB v2023.1.0) |

## Notes

- The Windows image contains Microsoft's CRT and SDK under their license: don't push it to a public registry.
- Linux builds use `-mavx2 -mfma` and Windows `/arch:AVX2`: the game needs a CPU with AVX2 (2013+).
- On a Windows host, build trees live in the `raphengine2-build-<target>` Docker volume, not on the Windows drive.
  `docker volume rm raphengine2-build-windows` gives a clean build.
