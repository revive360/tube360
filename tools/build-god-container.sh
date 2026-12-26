#!/usr/bin/env bash
# Package one verified release as a self-installing GOD; no console upload.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
if [[ $# -lt 1 || $# -gt 2 ]]; then
    echo "Usage: tools/build-god-container.sh APP_RELEASE.zip [ISO2GOD_NEXT_CLI]" >&2
    exit 2
fi
app_zip=$1
converter="$root/.work/tools/iso2god-next/target/release/iso2god-next"
if [[ $# == 2 ]]; then converter=$2; fi
image=$(cat "$root/.github/devkit-image.txt")
[[ $image =~ ^ghcr\.io/revive360/devkit@sha256:[0-9a-f]{64}$ ]] || exit 2
[[ -x $converter ]] || { echo "Build iso2god-next 1.3.0 CLI first; see docs/BUILD.md." >&2; exit 2; }
cd "$root"
mkdir -p .work/ubuntu-check
python3 tools/package-god.py --app-zip "$app_zip" --prepare-only > .work/god-input.json
manifest_hash=$(python3 -c 'import json;print(json.load(open(".work/god-input.json"))["manifest_sha256"])')
version=$(python3 -c 'import json;print(json.load(open(".work/god-input.json"))["version"])')
[[ $manifest_hash =~ ^[0-9a-f]{64}$ ]] || exit 2
build_dir=".work/god-build/$manifest_hash"
docker run --rm --init \
    --user "$(id -u):$(id -g)" --workdir /workspace \
    --mount "type=bind,source=$root,target=/workspace" \
    --env "TUBE360_GOD_MANIFEST_SHA256=$manifest_hash" \
    --env "TUBE360_GOD_BUILD_DIR=$build_dir" --env "TUBE360_VERSION=$version" \
    --env XDG_CACHE_HOME=/workspace/.work/container-cache \
    --env XDG_CONFIG_HOME=/workspace/.work/container-config \
    "$image" bash -c 'set -euo pipefail
        python3 tools/prepare-native-display.py "$XSDK_DIR" "$V4X_DIR"
        export XSDK_DIR=/workspace/.work/native-display/xsdk
        export V4X_DIR=/workspace/.work/native-display/vulkan4xenon
        python3 tools/prepare-video-memory.py "$V4X_DIR"
        python3 tools/prepare-boot-diagnostics.py "$XSDK_DIR" "$V4X_DIR"
        python3 tools/prepare-storage-notice.py "$XSDK_DIR"
        python3 tools/prepare-video-policy.py "$XSDK_DIR" "$V4X_DIR"
        python3 tools/prepare-remote-input.py "$XSDK_DIR"
        make -C "$XSDK_DIR" -j2 "TOOLCHAIN=$XSDK_TOOLCHAIN/bin/powerpc-xsdk-elf-" build/libxsdk.a build/host/libxsc.so
        if [[ ! -f client/x360/shaders_bundle.c ]]; then
            python3 "$V4X_DIR/tools/build_shaders.py" --xost "$XSDK_DIR/xenos-toolchain" \
                --glslang "$(command -v glslangValidator)" --optimize \
                --output client/x360/shaders_bundle client/shaders/*.vert client/shaders/*.frag
        fi
        cmake -S client/x360 -B "$TUBE360_GOD_BUILD_DIR" \
            -DCMAKE_TOOLCHAIN_FILE="$XSDK_DIR/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="$XSDK_TOOLCHAIN" \
            -DV4X_DIR="$V4X_DIR" -DSDL3_DIR="$SDL3_XENON_DIR" \
            -DFFMPEG_PREFIX=/opt/devkit/.deps/tube360/.work/ffmpeg-xbox \
            -DAPP_NAME=Tube360 -DCMAKE_BUILD_TYPE=Release -DTUBE360_BUILD_ID=1 \
            -DTUBE360_VERSION="$TUBE360_VERSION" \
            -DTUBE360_GOD_MANIFEST_SHA256="$TUBE360_GOD_MANIFEST_SHA256"
        cmake --build "$TUBE360_GOD_BUILD_DIR" -j2 --target tube360-god-bootstrap'
python3 tools/package-god.py --app-zip "$app_zip" --iso2god "$converter" --build-dir "$build_dir"
