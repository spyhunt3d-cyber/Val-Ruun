#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="/home/brenden/Documents/ValdruunTheWakingContinent/valdruun"
PROJECT_FILE="${REPO_ROOT}/Valdruun/Valdruun.uproject"
ENGINE_ROOT="/home/brenden/UnrealEngine"
UNREAL_EDITOR="${ENGINE_ROOT}/Engine/Binaries/Linux/UnrealEditor"

if [[ ! -d "${REPO_ROOT}" ]]; then
    echo "ERROR: Repo root not found: ${REPO_ROOT}" >&2
    exit 1
fi

if [[ ! -f "${PROJECT_FILE}" ]]; then
    echo "ERROR: Project file not found: ${PROJECT_FILE}" >&2
    exit 1
fi

if [[ ! -x "${UNREAL_EDITOR}" ]]; then
    echo "ERROR: UnrealEditor not executable: ${UNREAL_EDITOR}" >&2
    echo "Expected source install at: ${ENGINE_ROOT}" >&2
    exit 1
fi

cd "${REPO_ROOT}"

# CachyOS/KDE Wayland + NVIDIA can be unstable with Unreal.
# Default to X11/XWayland unless explicitly overridden:
#   SDL_VIDEODRIVER=wayland ./tools/launch_editor.sh
#   SDL_VIDEODRIVER= ./tools/launch_editor.sh
: "${SDL_VIDEODRIVER:=x11}"
export SDL_VIDEODRIVER

echo "Launching Valdruun in Unreal Editor"
echo "  Engine:          ${UNREAL_EDITOR}"
echo "  Project:         ${PROJECT_FILE}"
echo "  SDL_VIDEODRIVER: ${SDL_VIDEODRIVER}"
echo "  Extra args:      $*"

exec "${UNREAL_EDITOR}" "${PROJECT_FILE}" "$@"
