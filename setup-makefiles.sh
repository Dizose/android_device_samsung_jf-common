#!/bin/bash
set -e
MY_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ANDROID_ROOT="$(cd "${MY_DIR}/../../.." && pwd)"
cd "${ANDROID_ROOT}"
export PYTHONPATH="${ANDROID_ROOT}/tools/extract-utils${PYTHONPATH:+:${PYTHONPATH}}"
exec python3 "${MY_DIR}/extract-files.py" --regenerate_makefiles "$@"
