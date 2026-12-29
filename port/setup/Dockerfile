# Where ps3make.sh builds the package maker for players: Ubuntu 22.04 (glibc 2.35), as port/release/Dockerfile, with SDL3 as a
# static library for both systems, so that each program is one file. SDL finds the display's libraries as it starts.
#   docker build -t bt3-ps3make port/setup
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive LANG=C.UTF-8
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl build-essential cmake ninja-build pkg-config mingw-w64 perl openssl xvfb xauth \
        libwayland-dev libxkbcommon-dev wayland-protocols libdecor-0-dev libx11-dev libxext-dev libxrandr-dev \
        libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev libdrm-dev libgbm-dev libegl1-mesa-dev \
        libgl1-mesa-dev libgles2-mesa-dev libdbus-1-dev \
    && rm -rf /var/lib/apt/lists/* \
    && update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix \
    && update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
ARG SDL_VERSION=3.4.12
RUN curl -fsSL -o /tmp/sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-${SDL_VERSION}/SDL3-${SDL_VERSION}.tar.gz \
    && tar -xzf /tmp/sdl.tar.gz -C /tmp && cd /tmp/SDL3-${SDL_VERSION} \
    && set -- -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF \
              -DSDL_EXAMPLES=OFF -DSDL_AUDIO=OFF -DSDL_CAMERA=OFF -DSDL_JOYSTICK=OFF -DSDL_HAPTIC=OFF -DSDL_SENSOR=OFF -DSDL_GPU=OFF \
    && cmake -B /tmp/linux "$@" -DCMAKE_INSTALL_PREFIX=/opt/sdl3-linux && cmake --build /tmp/linux -j6 && cmake --install /tmp/linux \
    && cmake -B /tmp/win "$@" -DCMAKE_INSTALL_PREFIX=/opt/sdl3-win -DCMAKE_TOOLCHAIN_FILE=$PWD/build-scripts/cmake-toolchain-mingw64-x86_64.cmake \
    && cmake --build /tmp/win -j6 && cmake --install /tmp/win && rm -rf /tmp/*
WORKDIR /src
