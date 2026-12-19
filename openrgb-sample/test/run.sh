#!/usr/bin/env bash
# Builds the sample driver against a stand-in for hidapi and checks every report it sends
# against the exchanges captured from the real mouse (vectors/). Needs only g++ (or CXX): no
# OpenRGB, no hidapi, no device.
#   openrgb-sample/test/run.sh
set -euo pipefail

sample="$(cd "$(dirname "$0")/.." && pwd)"
driver="$sample/Controllers/DuckySecretMRetroController"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror \
  -I "$sample/test/fake" -I "$driver" \
  "$driver/DuckySecretMRetroController.cpp" "$sample/test/check-reports.cpp" \
  -o "$work/check-reports"
"$work/check-reports" "$sample/../vectors/all-exchanges.txt" "$sample/../vectors/protocol-vectors.txt"
