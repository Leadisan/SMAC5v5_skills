#!/usr/bin/env bash
set -euo pipefail
export PYTHONNOUSERSITE=1
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY all_proxy ALL_PROXY
export no_proxy=127.0.0.1,localhost NO_PROXY=127.0.0.1,localhost

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export SC2PATH="${SC2PATH:-${ROOT_DIR}/StarCraftII}"

PYTHON="${ROOT_DIR}/.conda-py310/bin/python"
if [[ ! -x "${PYTHON}" ]]; then
  PYTHON="${ROOT_DIR}/SMAC_skills/sc2_skill_adapter/.venv/bin/python"
fi

mkdir -p "${ROOT_DIR}/artifacts"
"${PYTHON}" "${ROOT_DIR}/smoke_test.py" 2>&1 | tee "${ROOT_DIR}/artifacts/smoke.log"
