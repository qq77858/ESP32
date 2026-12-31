#!/usr/bin/env bash
set -euo pipefail
project="$(cd "$(dirname "$0")/.." && pwd)"
base="${BASELINE_DIR:-$project/../LD2410C/releases/v1.2.0}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
source="$project/source/WiFiRepeater"
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I "$source" "$project/tests/ota_image_gate_test.cpp" -o "$work/ota-test"
"$work/ota-test" "$base/LD2410C-v1.2.0-OTA.bin" "$base/LD2410C-v1.2.0-factory.bin"
# Only the controller is compiled here against designated host test doubles.
cp "$source/WebUi.h" "$source/WebUi.cpp" "$work/"
g++ -std=c++11 -Wall -Wextra -Werror -I"$project/tests/web/stubs" -I"$work" "$work/WebUi.cpp" "$project/tests/web/routes_test.cpp" -o "$work/web-routes-test"
"$work/web-routes-test"
node "$project/tests/web/ui_test.cjs"
# Provisioning policy uses fake fixture passwords only; records remain JSON-safe.
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I "$source" "$project/tests/provision_record_test.cpp" -o "$work/provision-record-test"
"$work/provision-record-test"
# Actual Security.cpp with NVS/entropy/WebServer host doubles; no real device or password.
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I"$project/tests/security/host-stubs" -I"$source" "$source/Security.cpp" "$project/tests/security/security_boot_test.cpp" -o "$work/security-generic-test"
"$work/security-generic-test"
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -I"$project/tests/security/host-stubs" -I"$source" '-DWR_INITIAL_ADMIN_PASSWORD="fixture-private"' '-DWR_PROVISION_ID="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"' "$source/Security.cpp" "$project/tests/security/security_boot_test.cpp" -o "$work/security-fixture-test"
"$work/security-fixture-test"
