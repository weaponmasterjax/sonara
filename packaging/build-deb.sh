#!/bin/sh
set -e
cd "$(dirname "$0")/.."
cmake -S . -B build-deb -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-deb
cpack --config build-deb/CPackConfig.cmake -B dist
ls -l dist/*.deb
