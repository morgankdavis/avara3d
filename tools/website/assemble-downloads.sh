#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/../.." && pwd)"

absolute_from_repo() {
    local path="$1"

    if [[ "${path}" == /* ]]; then
        printf '%s\n' "${path}"
    else
        printf '%s/%s\n' "${REPO_ROOT}" "${path}"
    fi
}

CHANNEL="${A3D_DOWNLOAD_CHANNEL:-${CI_COMMIT_BRANCH:-}}"

PIPELINE_IID="${CI_PIPELINE_IID:-local}"

# Archive roots follow the CI package names. CMake uses relwithdebinfo for Profile.
case "${CHANNEL}" in
    stable)
        PUBLIC_LABEL="Stable"
        CONFIG_DIR="release"
        LINUX_ROOT="${A3D_LINUX_RELEASE:-avara3d-linux-x86_64-release-${CHANNEL}-${PIPELINE_IID}}"
        MACOS_ROOT="${A3D_MACOS_RELEASE:-avara3d-macos-universal-release-${CHANNEL}-${PIPELINE_IID}}"
        WINDOWS_ROOT="${A3D_WINDOWS_RELEASE:-avara3d-windows-x86_64-release-${CHANNEL}-${PIPELINE_IID}}"
        ;;
    testing)
        PUBLIC_LABEL="Preview"
        CONFIG_DIR="relwithdebinfo"
        LINUX_ROOT="avara3d-linux-x86_64-profile-${CHANNEL}-${PIPELINE_IID}"
        MACOS_ROOT="avara3d-macos-universal-profile-${CHANNEL}-${PIPELINE_IID}"
        WINDOWS_ROOT="avara3d-windows-x86_64-profile-${CHANNEL}-${PIPELINE_IID}"
        ;;
    *)
        printf 'error: A3D_DOWNLOAD_CHANNEL must be stable or testing\n' >&2
        exit 1
        ;;
esac

for root in "${LINUX_ROOT}" "${MACOS_ROOT}" "${WINDOWS_ROOT}"; do
    if [[ ! "${root}" =~ ^avara3d-[a-zA-Z0-9._-]+$ ]]; then
        printf 'error: invalid package directory name: %s\n' "${root}" >&2
        exit 1
    fi
done

if [[ -n "${A3D_DOWNLOAD_ARTIFACTS_DIR:-}" ]]; then
    # CI must consume the three artifacts from this pipeline, even if local builds exist.
    LINUX_INPUT_DIR="${A3D_DOWNLOAD_ARTIFACTS_DIR}/${LINUX_ROOT}"
    MACOS_INPUT_DIR="${A3D_DOWNLOAD_ARTIFACTS_DIR}/${MACOS_ROOT}"
    WINDOWS_INPUT_DIR="${A3D_DOWNLOAD_ARTIFACTS_DIR}/${WINDOWS_ROOT}"
else
    LINUX_INPUT_DIR="$(absolute_from_repo "${A3D_DOWNLOAD_LINUX_DIR:-avara3d/linux/${CONFIG_DIR}}")"
    MACOS_INPUT_DIR="$(absolute_from_repo "${A3D_DOWNLOAD_MACOS_DIR:-avara3d/macos/${CONFIG_DIR}}")"
    WINDOWS_INPUT_DIR="$(absolute_from_repo "${A3D_DOWNLOAD_WINDOWS_DIR:-avara3d/windows/${CONFIG_DIR}}")"
fi

OUTPUT_DIR="$(
    absolute_from_repo \
        "${A3D_DOWNLOAD_OUTPUT_DIR:-build-downloads}"
)"

TEMP_DIR="${OUTPUT_DIR}.tmp.$$"

cleanup() {
    rm -rf -- "${TEMP_DIR}"
}

trap cleanup EXIT

for command in tar zip python3; do
    if ! command -v "${command}" >/dev/null 2>&1; then
        printf 'error: required command not found: %s\n' "${command}" >&2
        exit 1
    fi
done

for input_dir in \
        "${LINUX_INPUT_DIR}" \
        "${MACOS_INPUT_DIR}" \
        "${WINDOWS_INPUT_DIR}"; do

    if [[ ! -d "${input_dir}" || -z "$(find "${input_dir}" -type f -size +0c -print -quit)" ]]; then
        printf 'error: missing or empty package directory: %s\n' "${input_dir}" >&2
        exit 1
    fi

    if [[ -n "${A3D_DOWNLOAD_ARTIFACTS_DIR:-}" || -f "${input_dir}/manifest.toml" ]]; then
        if ! grep -Eq "^type = \"${CONFIG_DIR}\"[[:space:]]*$" "${input_dir}/manifest.toml"; then
            printf 'error: expected a %s package in %s\n' "${CONFIG_DIR}" "${input_dir}" >&2
            exit 1
        fi
    fi

    for file in "${input_dir}"/docs/api/{index.html,doxygen-awesome.css,avara3d.css}; do
        if [[ ! -f "${file}" || ! -s "${file}" ]]; then
            printf 'error: missing or empty API documentation file: %s\n' "${file}" >&2
            exit 1
        fi
    done
done

FULL_COMMIT="$(
    if [[ -n "${CI_COMMIT_SHA:-}" ]]; then
        printf '%s\n' "${CI_COMMIT_SHA}"
    else
        git -C "${REPO_ROOT}" rev-parse HEAD 2>/dev/null ||
            printf 'unknown\n'
    fi
)"

SHORT_COMMIT="$(
    if [[ -n "${CI_COMMIT_SHORT_SHA:-}" ]]; then
        printf '%s\n' "${CI_COMMIT_SHORT_SHA}"
    else
        git -C "${REPO_ROOT}" rev-parse --short=12 HEAD 2>/dev/null ||
            printf 'unknown\n'
    fi
)"

BRANCH="${CI_COMMIT_BRANCH:-${CHANNEL}}"
BUILD_TIME="${CI_PIPELINE_CREATED_AT:-$(date -u +'%Y-%m-%dT%H:%M:%SZ')}"

LINUX_FILENAME="${LINUX_ROOT}.tar.gz"
MACOS_FILENAME="${MACOS_ROOT}.zip"
WINDOWS_FILENAME="${WINDOWS_ROOT}.zip"

rm -rf -- "${TEMP_DIR}"
mkdir -p -- "${TEMP_DIR}/output"

cp -a -- "${LINUX_INPUT_DIR}/." "${TEMP_DIR}/${LINUX_ROOT}"
cp -a -- "${MACOS_INPUT_DIR}/." "${TEMP_DIR}/${MACOS_ROOT}"
cp -a -- "${WINDOWS_INPUT_DIR}/." "${TEMP_DIR}/${WINDOWS_ROOT}"

(
    cd -- "${TEMP_DIR}"
    tar -czf "output/${LINUX_FILENAME}" "${LINUX_ROOT}"
    zip -q -r -y "output/${MACOS_FILENAME}" "${MACOS_ROOT}"
    zip -q -r "output/${WINDOWS_FILENAME}" "${WINDOWS_ROOT}"
)

export A3D_MANIFEST_OUTPUT_DIR="${TEMP_DIR}/output"
export A3D_MANIFEST_CMAKE_FILE="${REPO_ROOT}/CMakeLists.txt"
export A3D_MANIFEST_CHANNEL="${CHANNEL}"
export A3D_MANIFEST_PUBLIC_LABEL="${PUBLIC_LABEL}"
export A3D_MANIFEST_BRANCH="${BRANCH}"
export A3D_MANIFEST_COMMIT="${FULL_COMMIT}"
export A3D_MANIFEST_SHORT_COMMIT="${SHORT_COMMIT}"
export A3D_MANIFEST_PIPELINE_IID="${PIPELINE_IID}"
export A3D_MANIFEST_PIPELINE_URL="${CI_PIPELINE_URL:-}"
export A3D_MANIFEST_BUILD_TIME="${BUILD_TIME}"
export A3D_MANIFEST_LINUX_FILE="${LINUX_FILENAME}"
export A3D_MANIFEST_MACOS_FILE="${MACOS_FILENAME}"
export A3D_MANIFEST_WINDOWS_FILE="${WINDOWS_FILENAME}"

python3 <<'PY'
import hashlib
import json
import os
import re
from pathlib import Path

output_dir = Path(os.environ["A3D_MANIFEST_OUTPUT_DIR"])
cmake_file = Path(os.environ["A3D_MANIFEST_CMAKE_FILE"])

cmake_source = cmake_file.read_text(encoding="utf-8")
project_match = re.search(
    r"\bproject\s*\(\s*avara3d\b(?P<body>.*?)\)",
    cmake_source,
    flags=re.IGNORECASE | re.DOTALL,
)

if project_match is None:
    raise SystemExit("could not find avara3d project() declaration")

version_match = re.search(
    r"\bVERSION\s+([0-9]+(?:\.[0-9]+){2})\b",
    project_match.group("body"),
    flags=re.IGNORECASE,
)

if version_match is None:
    raise SystemExit("could not find avara3d project version")

version = version_match.group(1)

package_specs = {
    "linux": {
        "label": "Linux",
        "architecture": "x86-64",
        "format": "tar.gz",
        "filename": os.environ["A3D_MANIFEST_LINUX_FILE"],
    },
    "macos": {
        "label": "macOS",
        "architecture": "Universal",
        "format": "zip",
        "filename": os.environ["A3D_MANIFEST_MACOS_FILE"],
    },
    "windows": {
        "label": "Windows",
        "architecture": "x86-64",
        "format": "zip",
        "filename": os.environ["A3D_MANIFEST_WINDOWS_FILE"],
    },
}

checksum_lines = []

for package in package_specs.values():
    package_path = output_dir / package["filename"]

    digest = hashlib.sha256()
    with package_path.open("rb") as package_file:
        for block in iter(lambda: package_file.read(1024 * 1024), b""):
            digest.update(block)

    package["size"] = package_path.stat().st_size
    package["sha256"] = digest.hexdigest()

    checksum_lines.append(
        f'{package["sha256"]}  {package["filename"]}'
    )

pipeline_iid = os.environ["A3D_MANIFEST_PIPELINE_IID"]
pipeline_value = (
    int(pipeline_iid)
    if pipeline_iid.isdigit()
    else None
)

manifest = {
    "schemaVersion": 1,
    "channel": os.environ["A3D_MANIFEST_CHANNEL"],
    "publicLabel": os.environ["A3D_MANIFEST_PUBLIC_LABEL"],
    "version": version,
    "buildNumber": pipeline_value,
    "branch": os.environ["A3D_MANIFEST_BRANCH"],
    "commit": os.environ["A3D_MANIFEST_COMMIT"],
    "shortCommit": os.environ["A3D_MANIFEST_SHORT_COMMIT"],
    "pipelineIid": pipeline_value,
    "pipelineUrl": os.environ["A3D_MANIFEST_PIPELINE_URL"] or None,
    "builtAt": os.environ["A3D_MANIFEST_BUILD_TIME"],
    "packages": package_specs,
}

with (output_dir / "downloads.json").open("w", encoding="utf-8") as file:
    json.dump(manifest, file, indent=4)
    file.write("\n")

with (output_dir / "SHA256SUMS").open("w", encoding="utf-8") as file:
    file.write("\n".join(checksum_lines))
    file.write("\n")
PY

mkdir -p -- "$(dirname -- "${OUTPUT_DIR}")"
rm -rf -- "${OUTPUT_DIR}"
mv -- "${TEMP_DIR}/output" "${OUTPUT_DIR}"

rm -rf -- "${TEMP_DIR}"
trap - EXIT

printf '\nDownload bundle assembled successfully:\n  %s\n' \
    "${OUTPUT_DIR}"

find "${OUTPUT_DIR}" \
    -maxdepth 1 \
    -type f \
    -printf '  %f\n' |
    sort

