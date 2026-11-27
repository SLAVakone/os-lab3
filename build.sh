#!/bin/bash
set -e
cd "$(dirname "$0")"
git pull --ff-only || true
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
echo "Готово. Запусти: ./build/lab3"
