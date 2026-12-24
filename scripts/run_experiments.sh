#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CONFIG="${1:-${ROOT}/configs/smoke_experiments.json}"

if [[ -x "${ROOT}/.venv/bin/python" ]]; then
  PYTHON="${ROOT}/.venv/bin/python"
else
  PYTHON="${PYTHON:-python3}"
fi

if [[ ! -x "${ROOT}/build/routeopt" ]]; then
  echo "Building Release binary..."
  cmake -S "${ROOT}" -B "${ROOT}/build" -DCMAKE_BUILD_TYPE=Release
  cmake --build "${ROOT}/build" -j
fi

export ROUTEOPT_BIN="${ROOT}/build/routeopt"
cd "${ROOT}"
"${PYTHON}" "${ROOT}/scripts/collect_environment.py"
RUN_LOG="$("${PYTHON}" "${ROOT}/scripts/run_experiments.py" --config "${CONFIG}")"
echo "${RUN_LOG}"
RUN_ID="$(printf '%s\n' "${RUN_LOG}" | awk '/^Run ID:/ {print $3}')"
if [[ -n "${RUN_ID}" ]]; then
  "${PYTHON}" "${ROOT}/scripts/summarize_results.py" --run-id "${RUN_ID}"
  "${PYTHON}" "${ROOT}/scripts/generate_plots.py" --run-id "${RUN_ID}"
fi
