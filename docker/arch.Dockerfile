# Same environment as the Arch dev machine, frozen on an Arch Linux Archive snapshot.
# Bump ARCH_SNAPSHOT when you want the image to follow a new `pacman -Syu`.
FROM archlinux:base

ARG ARCH_SNAPSHOT=2026/08/18

# X11/Wayland headers: imgui and GLFW pick their code paths with __has_include
RUN echo "Server = https://archive.archlinux.org/repos/${ARCH_SNAPSHOT}/\$repo/os/\$arch" > /etc/pacman.d/mirrorlist \
    && pacman -Syyuu --noconfirm \
    && pacman -S --noconfirm --needed \
        base-devel cmake git python \
        glm glfw freetype2 assimp onetbb mesa \
        libx11 libxrandr libxinerama libxcursor libxi libxkbcommon wayland \
    && pacman -Scc --noconfirm \
    && git config --system --add safe.directory '*'

LABEL org.raphengine2.snapshot="${ARCH_SNAPSHOT}"
