# Source before running native games: clears proxy env vars so websocket-client
# connects directly to the loopback SC2 websocket.
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY all_proxy ALL_PROXY
export no_proxy=127.0.0.1,localhost NO_PROXY=127.0.0.1,localhost

_SC2ENV_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
_REPO_ROOT="$(cd "${_SC2ENV_DIR}/../../.." && pwd)"
export SC2PATH="${SC2PATH:-${_REPO_ROOT}/StarCraftII}"
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
PY="${_REPO_ROOT}/SMAC_skills/sc2_skill_adapter/.venv/bin/python"

export TMPDIR="${_SC2ENV_DIR}/tmp"
mkdir -p "$TMPDIR"
