#!/usr/bin/env bash
set -euo pipefail
export PYTHONNOUSERSITE=1

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SKILLS_DIR="${ROOT_DIR}/SMAC_skills"
SMACV2_DIR="${ROOT_DIR}/smacv2"
ADAPTER_DIR="${SKILLS_DIR}/sc2_skill_adapter"
VENV_DIR="${ADAPTER_DIR}/.venv"
SMACV2_PATCH="${ROOT_DIR}/patches/smacv2-visible-rows-v2.patch"
SMACV2_SOURCE="${SMACV2_DIR}/smacv2/env/starcraft2/starcraft2.py"

# Resolve Python 3.10+ interpreter
if [[ -x "${ROOT_DIR}/.conda-py310/bin/python" ]]; then
  BASE_PYTHON="${ROOT_DIR}/.conda-py310/bin/python"
elif command -v python3.10 >/dev/null 2>&1; then
  BASE_PYTHON="$(command -v python3.10)"
else
  BASE_PYTHON="$(command -v python3)"
fi

# Link external SC2PATH into ./StarCraftII if provided
if [[ -n "${SC2PATH:-}" && -x "${SC2PATH}/Versions/Base75689/SC2_x64" && ! -e "${ROOT_DIR}/StarCraftII" ]]; then
  ln -s "${SC2PATH}" "${ROOT_DIR}/StarCraftII"
fi

if [[ ! -x "${ROOT_DIR}/StarCraftII/Versions/Base75689/SC2_x64" ]]; then
  printf 'ERROR: missing StarCraft II 4.10 executable at %s/StarCraftII/Versions/Base75689/SC2_x64\n' "${ROOT_DIR}" >&2
  printf 'Run ./install_sc2le.sh first (or export SC2PATH=/path/to/StarCraftII).\n' >&2
  exit 1
fi

# Ensure SMACv2 maps are installed in StarCraftII/Maps/SMAC_Maps
mkdir -p "${ROOT_DIR}/StarCraftII/Maps/SMAC_Maps"
cp -n "${SMACV2_DIR}/smacv2/env/starcraft2/maps/SMAC_Maps/"*.SC2Map \
  "${ROOT_DIR}/StarCraftII/Maps/SMAC_Maps/" || true

# Verify patched SMACv2 observation source hash
source_sha="$(sha256sum "${SMACV2_SOURCE}" | cut -d' ' -f1)"
case "${source_sha}" in
  c057257ee7d154cabd9edab4251394b5e746364a6ecedf14d3ade0d9cad81594)
    printf 'Verified patched SMACv2 observation source (%s)\n' "${source_sha:0:12}"
    ;;
  b7d81ddd20d2213f5af5b00266210b46bb78b0bd6534eb6f6e2751d0600d53fa)
    patch -p1 -d "${SMACV2_DIR}" < "${SMACV2_PATCH}"
    ;;
  *)
    printf 'ERROR: unexpected SMACv2 observation source hash: %s\n' "${source_sha}" >&2
    exit 1
    ;;
esac

if [[ ! -x "${VENV_DIR}/bin/python" ]]; then
  "${BASE_PYTHON}" -m venv "${VENV_DIR}"
fi

"${VENV_DIR}/bin/python" -m pip install --upgrade pip
"${VENV_DIR}/bin/python" -m pip install \
  "googleapis-common-protos==1.57.0" \
  -r "${ADAPTER_DIR}/requirements.txt"
"${VENV_DIR}/bin/python" -m pip check

unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY all_proxy ALL_PROXY
export no_proxy=127.0.0.1,localhost NO_PROXY=127.0.0.1,localhost
export SC2PATH="${ROOT_DIR}/StarCraftII"
export PYTHONPATH="${ADAPTER_DIR}"

"${VENV_DIR}/bin/python" "${ADAPTER_DIR}/run.py" check
printf 'SMAC skills environment READY. Run ./run_smac_smoke.sh or python3 scripts/reproduce_best.py --help\n'
