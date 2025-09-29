#!/usr/bin/env bash
set -euo pipefail

PROJ_NAME="dircleanerd"
SRC_DIR="src"
BIN="./${PROJ_NAME}"

mkdir -p "${SRC_DIR}"

echo "[build] Compiling ${PROJ_NAME}..."
g++ -std=gnu++17 -O2 -Wall -Werror \
    "${SRC_DIR}/main.cpp" \
    "${SRC_DIR}/daemon.cpp" \
    "${SRC_DIR}/config.cpp" \
    "${SRC_DIR}/cleaner.cpp" \
    -o "${BIN}"

echo "[build] Done -> ${BIN}"
echo "[build] No intermediate files left behind."
