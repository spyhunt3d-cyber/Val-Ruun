#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="/home/brenden/Documents/ValdruunTheWakingContinent/valdruun"
PROJECT_FILE="${REPO_ROOT}/Valdruun/Valdruun.uproject"
ENGINE_ROOT="/home/brenden/UnrealEngine"
UNREAL_EDITOR="${ENGINE_ROOT}/Engine/Binaries/Linux/UnrealEditor"
BUILD_SH="${ENGINE_ROOT}/Engine/Build/BatchFiles/Linux/Build.sh"
READINESS_PY="${REPO_ROOT}/tools/valdruun_readiness_check.py"

CHECK="${1:-all}"

case "${CHECK}" in
    all|todo|static-data|blueprint-surface)
        ;;
    *)
        echo "ERROR: Invalid readiness check: ${CHECK}" >&2
        echo "Valid checks: all, todo, static-data, blueprint-surface" >&2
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

if [[ ! -x "${UNREAL_EDITOR}" ]]; then
    echo "ERROR: UnrealEditor not executable: ${UNREAL_EDITOR}" >&2
    exit 1
fi

if [[ ! -x "${BUILD_SH}" ]]; then
    echo "ERROR: Unreal Build.sh not executable: ${BUILD_SH}" >&2
    exit 1
fi

if [[ ! -f "${READINESS_PY}" ]]; then
    echo "ERROR: Readiness checker not found: ${READINESS_PY}" >&2
    exit 1
fi

cd "${REPO_ROOT}"

echo "Val'Ruun local readiness"
echo "========================"
echo "Repo:       ${REPO_ROOT}"
echo "Project:    ${PROJECT_FILE}"
echo "Engine:     ${ENGINE_ROOT}"
echo "Editor:     ${UNREAL_EDITOR}"
echo "Build.sh:   ${BUILD_SH}"
echo "Check:      ${CHECK}"
echo

echo "Python:"
python3 --version
echo

echo "Engine association from .uproject:"
python3 -c 'import json; print(json.load(open("'"${PROJECT_FILE}"'")).get("EngineAssociation", "<missing>"))'
echo

if [[ -f "${ENGINE_ROOT}/Engine/Build/Build.version" ]]; then
    echo "Engine Build.version:"
    python3 -c 'import json; d=json.load(open("'"${ENGINE_ROOT}/Engine/Build/Build.version"'")); print(f"{d.get(chr(77)+chr(97)+chr(106)+chr(111)+chr(114)+chr(86)+chr(101)+chr(114)+chr(115)+chr(105)+chr(111)+chr(110))}.{d.get(chr(77)+chr(105)+chr(110)+chr(111)+chr(114)+chr(86)+chr(101)+chr(114)+chr(115)+chr(105)+chr(111)+chr(110))}.{d.get(chr(80)+chr(97)+chr(116)+chr(99)+chr(104)+chr(86)+chr(101)+chr(114)+chr(115)+chr(105)+chr(111)+chr(110))} {d.get(chr(66)+chr(114)+chr(97)+chr(110)+chr(99)+chr(104)+chr(78)+chr(97)+chr(109)+chr(101))} CL-{d.get(chr(67)+chr(104)+chr(97)+chr(110)+chr(103)+chr(101)+chr(108)+chr(105)+chr(115)+chr(116))}")'
    echo
fi

echo "Running non-UE readiness checker..."
python3 "${READINESS_PY}" "${CHECK}"
