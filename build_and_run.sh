#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

if ! dpkg -s libglfw3-dev libx11-dev libxext-dev libgl-dev >/dev/null 2>&1; then
    echo ">>> Installing build dependencies (GLFW3, X11, OpenGL, CMake)..."
    sudo apt-get update
    sudo apt-get install -y build-essential cmake git libglfw3-dev libx11-dev libxext-dev libgl-dev
fi

echo ">>> Configuring & building siege_pet..."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"

echo ">>> Launching siege_pet..."
cd build
exec ./siege_pet "$@"
