#!/usr/bin/env bash
set -euo pipefail
glslc shaders/room.vert -o shaders/room.vert.spv
glslc shaders/room.frag -o shaders/room.frag.spv
echo "Compiled shaders/room.{vert,frag}.spv"
