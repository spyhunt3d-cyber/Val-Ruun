#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="/home/brenden/Documents/ValdruunTheWakingContinent/valdruun"
PROJECT_FILE="${REPO_ROOT}/Valdruun/Valdruun.uproject"
ENGINE_ROOT="/home/brenden/UnrealEngine"
BUILD_SH="${ENGINE_ROOT}/Engine/Build/BatchFiles/Linux/Build.sh"

TARGET="ValdruunEditor"
PLATFORM="Linux"
CONFIGURATION="${1:-Development}"

case "${CONFIGURATION}" in
    Development|DebugGame|Debug|Shipping|Test)
        shift || true
        ;;
    *)
        echo "ERROR: Invalid configuration: ${CONFIGURATION}" >&2
        echo "Valid examples: Development, DebugGame, Debug, Shipping, Test" >&2
        exit 1
        ;;
esac

if [[ ! -d "${REPO_ROOT}" ]]; then
    echo "ERROR: Repo root not found: ${REPO_ROOT}" >&2
    exit 1
fi

if [[ ! -f "${PROJECT_FILE}" ]]; then
    echo "ERROR: Project file not found: ${PROJECT_FILE}" >&2
    exit 1
fi

if [[ ! -x "${BUILD_SH}" ]]; then
    echo "ERROR: Unreal Build.sh not executable: ${BUILD_SH}" >&2
    exit 1
fi

cd "${REPO_ROOT}"

echo "Building Valdruun Unreal editor target"
echo "  Target:        ${TARGET}"
echo "  Platform:      ${PLATFORM}"
echo "  Configuration: ${CONFIGURATION}"
echo "  Project:       ${PROJECT_FILE}"
echo "  Build script:  ${BUILD_SH}"
echo "  Extra args:    $*"

exec "${BUILD_SH}" \
    "${TARGET}" \
    "${PLATFORM}" \
    "${CONFIGURATION}" \
    "-Project=${PROJECT_FILE}" \
    -WaitMutex \
    -NoHotReloadFromIDE \
    "$@"
