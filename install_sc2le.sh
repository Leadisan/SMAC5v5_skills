#!/usr/bin/env bash
set -euo pipefail
export PYTHONNOUSERSITE=1

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DOWNLOAD_DIR="${ROOT_DIR}/downloads"
ENV_DIR="${ROOT_DIR}/.conda-py310"
SC2_ZIP="${DOWNLOAD_DIR}/SC2.4.10.zip"
MINIGAMES_ZIP="${DOWNLOAD_DIR}/mini_games.zip"
INSTALL_LOG="${ROOT_DIR}/artifacts/install.log"
SC2_SIZE=4115224017
MINIGAMES_SIZE=220642

mkdir -p "${DOWNLOAD_DIR}" "${ROOT_DIR}/artifacts"

# Create Python 3.10 environment via conda if available, otherwise python3.10 venv
if [[ ! -x "${ENV_DIR}/bin/python" ]]; then
  CONDA_EXE="${CONDA_EXE:-$(command -v conda || true)}"
  if [[ -n "${CONDA_EXE}" && -x "${CONDA_EXE}" ]]; then
    "${CONDA_EXE}" create --prefix "${ENV_DIR}" python=3.10 pip -y
  elif command -v python3.10 >/dev/null 2>&1; then
    python3.10 -m venv "${ENV_DIR}"
  else
    printf 'ERROR: neither conda nor python3.10 found in PATH. Install Python 3.10 first.\n' >&2
    exit 1
  fi
fi

download_with_resume() {
  local url="$1"
  local output="$2"
  local expected_size="$3"
  local attempt=0
  local current_size=0

  while true; do
    current_size=$(stat -c '%s' "${output}" 2>/dev/null || printf '0')
    if [[ "${current_size}" -eq "${expected_size}" ]]; then
      printf 'Download complete: %s (%s bytes)\n' "${output}" "${current_size}"
      return 0
    fi
    if [[ "${current_size}" -gt "${expected_size}" ]]; then
      printf 'ERROR: %s is larger than expected (%s > %s)\n' \
        "${output}" "${current_size}" "${expected_size}" >&2
      return 1
    fi

    attempt=$((attempt + 1))
    printf 'Download attempt %s: resuming %s at %s/%s bytes\n' \
      "${attempt}" "${output}" "${current_size}" "${expected_size}"

    curl -fL --connect-timeout 30 --speed-time 120 --speed-limit 1024 \
      --continue-at - --output "${output}" "${url}" || true

    sleep 3

    if [[ "${attempt}" -ge 50 ]]; then
      printf 'ERROR: download did not complete after %s attempts: %s\n' \
        "${attempt}" "${output}" >&2
      return 1
    fi
  done
}

exec > >(tee -a "${INSTALL_LOG}") 2>&1
printf '\n=== install started %s ===\n' "$(date --iso-8601=seconds)"

# Reuse existing SC2 4.10 installation if SC2PATH is already set and valid
if [[ -n "${SC2PATH:-}" && -x "${SC2PATH}/Versions/Base75689/SC2_x64" && ! -e "${ROOT_DIR}/StarCraftII" ]]; then
  ln -s "${SC2PATH}" "${ROOT_DIR}/StarCraftII"
  printf 'Linked existing StarCraft II 4.10 from SC2PATH=%s\n' "${SC2PATH}"
fi

if [[ ! -x "${ROOT_DIR}/StarCraftII/Versions/Base75689/SC2_x64" ]]; then
  download_with_resume \
    https://blzdistsc2-a.akamaihd.net/Linux/SC2.4.10.zip \
    "${SC2_ZIP}" "${SC2_SIZE}"
  unzip -tq -P iagreetotheeula "${SC2_ZIP}"
  unzip -q -o -P iagreetotheeula "${SC2_ZIP}" -d "${ROOT_DIR}"
fi

if [[ ! -d "${ROOT_DIR}/StarCraftII/Maps/mini_games" ]]; then
  download_with_resume \
    https://github.com/deepmind/pysc2/releases/download/v1.2/mini_games.zip \
    "${MINIGAMES_ZIP}" "${MINIGAMES_SIZE}"
  unzip -tq "${MINIGAMES_ZIP}"
  mkdir -p "${ROOT_DIR}/StarCraftII/Maps"
  unzip -q -o "${MINIGAMES_ZIP}" -d "${ROOT_DIR}/StarCraftII/Maps"
fi

# Copy SMACv2 maps into StarCraftII/Maps/SMAC_Maps if not already present
if [[ -d "${ROOT_DIR}/smacv2/smacv2/env/starcraft2/maps/SMAC_Maps" ]]; then
  mkdir -p "${ROOT_DIR}/StarCraftII/Maps/SMAC_Maps"
  cp -n "${ROOT_DIR}/smacv2/smacv2/env/starcraft2/maps/SMAC_Maps/"*.SC2Map \
    "${ROOT_DIR}/StarCraftII/Maps/SMAC_Maps/" || true
fi

# PySC2 4.0 and s2clientprotocol require protobuf 3.20.x
"${ENV_DIR}/bin/pip" install \
  "protobuf==3.20.3" \
  "googleapis-common-protos==1.57.0" \
  "pysc2==4.0.0"

export SC2PATH="${ROOT_DIR}/StarCraftII"
"${ROOT_DIR}/run_smoke.sh"
