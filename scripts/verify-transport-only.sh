#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
cd "$ROOT_DIR"

fail() {
    printf 'transport-only verification failed: %s\n' "$1" >&2
    exit 1
}

if rg -n 'add_library\s*\(\s*kvsWebrtcSignalingClient|install\s*\([^)]*kvsWebrtcSignalingClient|target_link_libraries\s*\([^)]*kvsWebrtcSignalingClient' CMakeLists.txt examples tst 2>/dev/null; then
    fail "kvsWebrtcSignalingClient is still part of the build graph"
fi

if [ -d src/source/Signaling ]; then
    fail "legacy AWS KVS signaling source directory still exists"
fi

if [ -d samples ]; then
    fail "legacy samples directory still exists; transport examples should live under examples"
fi

if rg -n 'pkg_check_modules\s*\(\s*LIBWEBSOCKETS|build_dependency\s*\(\s*websockets|LIBWEBSOCKETS_INCLUDE_DIRS|LIBWEBSOCKETS_LIBRARIES' CMakeLists.txt; then
    fail "core CMake still requires libwebsockets"
fi

if rg -n 'SignalingClient|SIGNALING_CHANNEL|ChannelInfo|signalingClient|AwsCredential|createSignaling|freeSignaling' src/include; then
    fail "public headers still expose AWS KVS signaling APIs or types"
fi

printf 'transport-only verification passed\n'
