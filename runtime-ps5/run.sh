#!/bin/bash
# Host side: build the PS5 runtime libraries in the toolchain container.
cd "$(dirname "$0")/.."
docker run --rm -v dirt2ps5-build-data:/build:ro -v i26ps5-build:/i26 -v "$PWD":/work:ro dirt2ps5-build:latest bash /work/runtime-ps5/build-runtime.sh
