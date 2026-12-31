#!/usr/bin/env bash
set -euo pipefail
glslc shaders/room.vert -o shaders/room.vert.spv
glslc shaders/room.frag -o shaders/room.frag.spv
glslc shaders/skinned.vert -o shaders/skinned.vert.spv
glslc shaders/video.vert -o shaders/video.vert.spv
glslc shaders/video.frag -o shaders/video.frag.spv
echo "Compiled shaders/{room,skinned,video}.spv"
