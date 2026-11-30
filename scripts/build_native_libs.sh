#!/usr/bin/env bash
# Optional helper: rebuild C++ forward-model shared libraries (.so) from source.
# Note: Prebuilt Linux x86_64 .so binaries are already included to satisfy exact
# SHA-256 audit locks in frozen manifests. Only run this script if your machine
# cannot load the prebuilt x86_64 binaries (e.g. different CPU architecture/glibc).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CXX="${CXX:-g++}"

build_one() {
  local src="$1"
  local dst="${src%.cpp}.so"
  printf 'Building %s -> %s\n' "${src#${ROOT_DIR}/}" "${dst#${ROOT_DIR}/}"
  "${CXX}" -O3 -shared -fPIC -std=c++17 "${src}" -o "${dst}"
}

build_one "${ROOT_DIR}/artifacts/protoss95_glm_20261125/skills/fm/combat_glm2.cpp"
build_one "${ROOT_DIR}/artifacts/protoss95_glm_20261125/skills/fm/combat_glm.cpp"
build_one "${ROOT_DIR}/artifacts/races_20261121/zerg/lookahead.cpp"
build_one "${ROOT_DIR}/artifacts/protoss95_20261124/skills/combat.cpp"
build_one "${ROOT_DIR}/artifacts/tz90_20261129/terran/terran_fm.cpp"

printf 'Done rebuilding core native C++ skill libraries.\n'
