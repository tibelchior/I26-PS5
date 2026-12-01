#!/bin/bash
cd "$(dirname "$0")/.."
docker run --rm -v dirt2ps5-build-data:/build:ro -v i26ps5-build:/i26 -v "$PWD":/work dirt2ps5-build:latest bash /work/tools/link-title.sh
