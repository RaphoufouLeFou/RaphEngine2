# Windows release builds from a Linux container (works with Docker Desktop on Windows Home).
# clang-cl + lld-link against the real MSVC CRT and Windows SDK, fetched by xwin:
# the output has the same ABI as a Visual Studio 2022 build.
# The Microsoft SDK/CRT inside this image are under Microsoft's license: keep the image private.
FROM ubuntu:24.04

ARG LLVM_VERSION=19
ARG XWIN_VERSION=0.10.0
# Empty = latest in the VS 2022 manifest at image build time, set them to freeze the SDK/CRT
ARG XWIN_SDK_VERSION=
ARG XWIN_CRT_VERSION=

# Ubuntu's LLVM has no clang-cl name, clang picks its cl mode from the name it's called by
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        clang-${LLVM_VERSION} lld-${LLVM_VERSION} llvm-${LLVM_VERSION} \
        cmake ninja-build python3 git curl ca-certificates \
    && rm -rf /var/lib/apt/lists/* \
    && ln -s clang /usr/lib/llvm-${LLVM_VERSION}/bin/clang-cl \
    && git config --system --add safe.directory '*'

ENV PATH=/usr/lib/llvm-${LLVM_VERSION}/bin:${PATH}

RUN curl -fsSL "https://github.com/Jake-Shadle/xwin/releases/download/${XWIN_VERSION}/xwin-${XWIN_VERSION}-x86_64-unknown-linux-musl.tar.gz" \
        | tar -xz -C /tmp \
    && mv "/tmp/xwin-${XWIN_VERSION}-x86_64-unknown-linux-musl/xwin" /usr/local/bin/xwin \
    && cd /tmp \
    && xwin --accept-license --manifest-version 17 --arch x86_64 \
        ${XWIN_SDK_VERSION:+--sdk-version $XWIN_SDK_VERSION} \
        ${XWIN_CRT_VERSION:+--crt-version $XWIN_CRT_VERSION} \
        splat --output /xwin \
    && rm -rf /tmp/.xwin-cache /tmp/xwin-*
