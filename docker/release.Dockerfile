# Linux release builds: Steam Runtime 3 "sniper" SDK (Debian 11, glibc 2.31).
# The game built here runs on any distro with glibc >= 2.31, and on Steam/Steam Deck.
# GCC 14 comes preinstalled, selected with /usr/share/steamrt/cmake/gcc-14.cmake.
ARG SNIPER_VERSION=3.0.20260316.216289
FROM registry.gitlab.steamos.cloud/steamrt/sniper/sdk:${SNIPER_VERSION}

# Usually already in the SDK, installed here so a missing one fails loudly
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        git python3 pkg-config \
        libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
        libxkbcommon-dev libwayland-dev libwayland-bin libegl-dev libgl-dev \
    && rm -rf /var/lib/apt/lists/* \
    && git config --system --add safe.directory '*'
